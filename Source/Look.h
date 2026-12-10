#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

/** Colours and type from DESIGN.md. */
namespace theme
{
const juce::Colour ground { 0xff05040c }, groundLow { 0xff030208 }, core { 0xff0b0918 }, purple { 0xff9333ea },
    violet { 0xff6d28d9 }, lilac { 0xffc084fc }, pale { 0xffe9d5ff }, cyan { 0xff22d3ee }, text { 0xffe2e8f0 },
    muted { 0xff94a3b8 }, amber { 0xfffbbf24 }, red { 0xfff87171 };

juce::Font display (float height, float kerning = 0.12f); // Orbitron Bold
juce::Font heavy (float height, float kerning = 0.08f);   // Orbitron Black
juce::Font body (float height);                           // Rajdhani SemiBold
juce::Font mono (float height);                           // Share Tech Mono

juce::Point<float> polar (juce::Point<float> centre, float radius, float angle);
/** Strokes a path with a soft halo, like a lit tube. */
void strokeGlow (juce::Graphics&, const juce::Path&, juce::Colour, float width, float strength = 1.0f);
/** Glass panel: faint fill, luminous top edge, one cut corner. */
void drawGlass (juce::Graphics&, juce::Rectangle<float>, float cut = 14.0f);
/** HUD corner brackets around a rectangle. */
void drawBrackets (juce::Graphics&, juce::Rectangle<float>, float length, juce::Colour);
/** Small inset display window. */
void drawWindow (juce::Graphics&, juce::Rectangle<float>);
}

/** Futuristic look: light-ring knobs with the value in the centre, a reactor-style main encoder, glass buttons.
    A slider's "kind" property picks the drawing: "knob" (default) or "encoder". "bipolar" draws the arc from the centre. */
class FutureLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;

    float glow = 0.5f;  // 0..1, set by the editor each frame
    float phase = 0.0f; // seconds of animation time
};

/** A row of lit segments for a stepped parameter. Click a segment, or use the arrow keys. */
class SegmentSelect : public juce::Component
{
public:
    SegmentSelect (juce::RangedAudioParameter& param, juce::StringArray items);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    int getSelected() const { return selected; }

private:
    void choose (int index);
    juce::StringArray items;
    int selected = 0;
    juce::ParameterAttachment attachment;
};
