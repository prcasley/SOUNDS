#include "Look.h"
#include "BinaryData.h"

namespace
{
constexpr float pi = juce::MathConstants<float>::pi;

juce::Typeface::Ptr face (const char* data, int size)
{
    return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
}

juce::Font make (const juce::Typeface::Ptr& typeface, float height, float kerning)
{
    return juce::Font (juce::FontOptions (typeface).withHeight (height)).withExtraKerningFactor (kerning);
}

juce::Point<float> polar (juce::Point<float> c, float radius, float angle)
{
    return { c.x + radius * std::sin (angle), c.y - radius * std::cos (angle) };
}

void drawCap (juce::Graphics& g, juce::Point<float> c, float r)
{
    // shadow, skirt, knurling, cap
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (c.x - r - 1.0f, c.y - r + 3.0f, r * 2.0f + 2.0f, r * 2.0f + 4.0f);
    g.setGradientFill ({ juce::Colour (0xff46425a), c.x, c.y - r, juce::Colour (0xff121018), c.x, c.y + r, false });
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    const int ridges = juce::jmax (18, (int) (r * 0.9f));
    for (int i = 0; i < ridges; ++i)
    {
        const float a = 2.0f * pi * (float) i / (float) ridges;
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawLine ({ polar (c, r * 0.80f, a), polar (c, r * 0.985f, a) }, 1.2f);
    }
    const float cr = r * 0.76f;
    g.setGradientFill ({ juce::Colour (0xff34313f), c.x, c.y - cr, juce::Colour (0xff0e0d14), c.x, c.y + cr, false });
    g.fillEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f);
    juce::Path shine;
    shine.addCentredArc (c.x, c.y, cr - 1.0f, cr - 1.0f, 0.0f, -0.9f, 0.9f, true);
    g.setColour (juce::Colours::white.withAlpha (0.22f));
    g.strokePath (shine, juce::PathStrokeType (1.2f));
}
}

juce::Font theme::display (float h, float k) { static auto t = face (BinaryData::Orbitron700_ttf, BinaryData::Orbitron700_ttfSize); return make (t, h, k); }
juce::Font theme::heavy (float h, float k)   { static auto t = face (BinaryData::Orbitron900_ttf, BinaryData::Orbitron900_ttfSize); return make (t, h, k); }
juce::Font theme::body (float h)             { static auto t = face (BinaryData::Rajdhani600_ttf, BinaryData::Rajdhani600_ttfSize); return make (t, h, 0.04f); }
juce::Font theme::mono (float h)             { static auto t = face (BinaryData::ShareTechMono_ttf, BinaryData::ShareTechMono_ttfSize); return make (t, h, 0.0f); }

void theme::drawScrew (juce::Graphics& g, float cx, float cy, float r, float slotAngle)
{
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillEllipse (cx - r - 1.0f, cy - r, r * 2.0f + 2.0f, r * 2.0f + 3.0f);
    g.setGradientFill ({ juce::Colour (0xff6b6878), cx, cy - r, juce::Colour (0xff24222c), cx, cy + r, false });
    g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.75f));
    g.drawLine ({ polar ({ cx, cy }, r * 0.7f, slotAngle), polar ({ cx, cy }, r * 0.7f, slotAngle + pi) }, 1.8f);
    g.drawLine ({ polar ({ cx, cy }, r * 0.7f, slotAngle + pi * 0.5f), polar ({ cx, cy }, r * 0.7f, slotAngle + pi * 1.5f) }, 1.8f);
}

void theme::drawLed (juce::Graphics& g, float cx, float cy, float r, juce::Colour colour, float brightness)
{
    g.setColour (juce::Colour (0xff15121d));
    g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
    if (brightness > 0.02f)
    {
        g.setColour (colour.withAlpha (0.22f * brightness));
        g.fillEllipse (cx - r * 2.4f, cy - r * 2.4f, r * 4.8f, r * 4.8f);
        g.setColour (colour.interpolatedWith (juce::Colours::white, 0.25f * brightness).withAlpha (0.25f + 0.75f * brightness));
        g.fillEllipse (cx - r * 0.82f, cy - r * 0.82f, r * 1.64f, r * 1.64f);
    }
}

void theme::drawRecess (juce::Graphics& g, juce::Rectangle<float> r, float corner, juce::Colour fill)
{
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), corner);
    g.setColour (fill);
    g.fillRoundedRectangle (r, corner);
    g.setGradientFill ({ juce::Colours::black.withAlpha (0.55f), r.getX(), r.getY(), juce::Colours::transparentBlack, r.getX(), r.getY() + 10.0f, false });
    g.fillRoundedRectangle (r, corner);
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

void HardwareLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                            float startAngle, float endAngle, juce::Slider& s)
{
    const auto kind = s.getProperties()["kind"].toString();
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
    const auto c = area.getCentre();
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool hot = s.isMouseOverOrDragging() || s.hasKeyboardFocus (false);

    if (kind == "switch")
    {
        const int steps = juce::jmax (2, (int) s.getProperties()["steps"]);
        const float r = size * 0.5f - 12.0f;
        const int current = juce::roundToInt (s.getValue());
        for (int i = 0; i < steps; ++i)
        {
            const auto p = polar (c, r + 7.0f, startAngle + (endAngle - startAngle) * (float) i / (float) (steps - 1));
            theme::drawLed (g, p.x, p.y, 3.0f, theme::cyan, i == current ? 1.0f : 0.0f);
        }
        const float br = r - 3.0f;
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillEllipse (c.x - br, c.y - br + 3.0f, br * 2.0f, br * 2.0f + 2.0f);
        g.setGradientFill ({ juce::Colour (0xff2c2a37), c.x, c.y - br, juce::Colour (0xff0d0c12), c.x, c.y + br, false });
        g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
        // pointer bar ("chicken head")
        juce::Path bar;
        bar.addRoundedRectangle (-br * 0.30f, -br * 1.02f, br * 0.60f, br * 1.9f, br * 0.22f);
        const auto t = juce::AffineTransform::rotation (angle).translated (c.x, c.y);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillPath (bar, t.translated (0.0f, 2.0f));
        g.setGradientFill ({ juce::Colour (hot ? 0xff6a6680 : 0xff55516a), c.x - br, c.y - br, juce::Colour (0xff1c1a26), c.x + br, c.y + br, false });
        g.fillPath (bar, t);
        g.setColour (theme::pale);
        g.drawLine ({ polar (c, br * 0.45f, angle), polar (c, br * 0.95f, angle) }, 2.2f);
        return;
    }

    const bool encoder = kind == "encoder";
    const float ringR = size * 0.5f - (encoder ? 9.0f : 5.0f);
    const float r = ringR - (encoder ? 15.0f : 8.0f);
    const bool bipolar = (bool) s.getProperties()["bipolar"];

    // LED ring
    const int leds = encoder ? 41 : 21;
    const float lit = pos * (float) (leds - 1);
    for (int i = 0; i < leds; ++i)
    {
        const float f = (float) i / (float) (leds - 1);
        const float mid = (float) (leds - 1) * 0.5f;
        const bool on = bipolar ? ((float) i >= juce::jmin (mid, lit) - 0.01f && (float) i <= juce::jmax (mid, lit) + 0.01f)
                                : (float) i <= lit + 0.01f;
        const auto p = polar (c, ringR, startAngle + f * (endAngle - startAngle));
        const auto colour = theme::purple.interpolatedWith (theme::cyan, encoder ? 1.0f - f : 0.0f);
        theme::drawLed (g, p.x, p.y, encoder ? 3.6f : 2.2f, colour, on ? (encoder ? 0.75f + 0.25f * glow : 1.0f) : 0.0f);
    }

    if (encoder)
    {
        g.setGradientFill ({ theme::purple.withAlpha (0.10f + 0.22f * glow), c.x, c.y, theme::purple.withAlpha (0.0f), c.x, c.y + ringR * 1.25f, true });
        g.fillEllipse (c.x - ringR * 1.25f, c.y - ringR * 1.25f, ringR * 2.5f, ringR * 2.5f);
    }
    drawCap (g, c, r);

    // pointer
    const auto tip = polar (c, r * 0.70f, angle), base = polar (c, r * 0.30f, angle);
    g.setColour ((hot ? theme::cyan : theme::pale).withAlpha (0.3f));
    g.drawLine ({ base, tip }, encoder ? 7.0f : 5.0f);
    g.setColour (hot ? theme::cyan : theme::pale);
    g.drawLine ({ base, tip }, encoder ? 3.2f : 2.4f);

    if (s.hasKeyboardFocus (false))
    {
        g.setColour (theme::cyan);
        g.drawEllipse (c.x - r - 2.0f, c.y - r - 2.0f, r * 2.0f + 4.0f, r * 2.0f + 4.0f, 1.5f);
    }
}

void HardwareLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool lamp = (bool) b.getProperties()["lamp"];
    const bool on = b.getToggleState();
    theme::drawRecess (g, r, 6.0f, juce::Colour (0xff050409));
    auto cap = r.reduced (3.0f).translated (0.0f, down ? 1.0f : 0.0f);
    if (lamp)
    {
        const float level = 0.55f + 0.45f * glow;
        g.setColour (theme::purple.withAlpha (0.25f * level));
        g.fillRoundedRectangle (r.expanded (5.0f), 10.0f);
        g.setGradientFill ({ theme::purple.interpolatedWith (juce::Colours::white, 0.12f * level), cap.getX(), cap.getY(),
                             theme::violet.darker (0.35f), cap.getX(), cap.getBottom(), false });
    }
    else
    {
        g.setGradientFill ({ juce::Colour (highlighted ? 0xff3d3a4c : 0xff302d3c), cap.getX(), cap.getY(), juce::Colour (0xff15141c), cap.getX(), cap.getBottom(), false });
    }
    g.fillRoundedRectangle (cap, 4.0f);
    g.setColour (juce::Colours::white.withAlpha (down ? 0.05f : 0.16f));
    g.fillRoundedRectangle (cap.withHeight (1.5f), 1.0f);
    if (b.getClickingTogglesState())
        theme::drawLed (g, cap.getX() + 11.0f, cap.getCentreY(), 3.2f, theme::amber, on ? 1.0f : 0.0f);
    if (b.hasKeyboardFocus (true))
    {
        g.setColour (theme::cyan);
        g.drawRoundedRectangle (r, 6.0f, 1.5f);
    }
}

void HardwareLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down)
{
    const bool lamp = (bool) b.getProperties()["lamp"];
    g.setColour (lamp ? juce::Colours::white : theme::text);
    g.setFont (lamp ? theme::heavy (17.0f, 0.3f) : theme::display (11.0f, 0.15f));
    auto r = b.getLocalBounds().translated (0, down ? 1 : 0);
    if (b.getClickingTogglesState())
        r.removeFromLeft (14);
    g.drawText (b.getButtonText(), r, juce::Justification::centred);
}
