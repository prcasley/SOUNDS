#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

/** Colours and type from DESIGN.md. */
namespace theme
{
const juce::Colour ground { 0xff050810 }, plateTop { 0xff1b1924 }, plateBottom { 0xff0d0c13 }, recess { 0xff0a0910 },
    well { 0xff070a14 }, border { 0xff2a2046 }, track { 0xff241b3a }, purple { 0xff9333ea }, violet { 0xff6d28d9 },
    lilac { 0xffc084fc }, pale { 0xffe9d5ff }, cyan { 0xff22d3ee }, text { 0xffe2e8f0 }, muted { 0xff94a3b8 },
    lcdTop { 0xff0b0720 }, lcdBottom { 0xff150b30 }, amber { 0xfffbbf24 }, red { 0xfff87171 };

juce::Font display (float height, float kerning = 0.12f); // Orbitron Bold
juce::Font heavy (float height, float kerning = 0.08f);   // Orbitron Black
juce::Font body (float height);                           // Rajdhani SemiBold
juce::Font mono (float height);                           // Share Tech Mono

void drawScrew (juce::Graphics&, float cx, float cy, float radius, float slotAngle);
void drawLed (juce::Graphics&, float cx, float cy, float radius, juce::Colour colour, float brightness);
/** Sunken panel: dark fill, shadow on the top edge, highlight on the bottom edge. */
void drawRecess (juce::Graphics&, juce::Rectangle<float>, float corner, juce::Colour fill);
}

/** Hardware look: knobs with skirts and LED rings, pointer switches, bevelled buttons.
    A slider's "kind" property picks the drawing: "knob" (default), "switch" or "encoder".
    "bipolar" lights the LED ring from the centre. "steps" is the number of switch positions. */
class HardwareLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;

    float glow = 0.5f; // 0..1, set by the editor each frame; drives the encoder ring and the ARISE lamp
};
