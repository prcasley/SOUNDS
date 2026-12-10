#include "Look.h"
#include "BinaryData.h"

namespace
{
constexpr float pi = juce::MathConstants<float>::pi;

juce::Typeface::Ptr face (const char* data, int size) { return juce::Typeface::createSystemTypefaceFor (data, (size_t) size); }

juce::Font make (const juce::Typeface::Ptr& typeface, float height, float kerning)
{
    return juce::Font (juce::FontOptions (typeface).withHeight (height)).withExtraKerningFactor (kerning);
}

juce::Path cutCorner (juce::Rectangle<float> r, float cut)
{
    juce::Path p;
    p.startNewSubPath (r.getX(), r.getY());
    p.lineTo (r.getRight() - cut, r.getY());
    p.lineTo (r.getRight(), r.getY() + cut);
    p.lineTo (r.getRight(), r.getBottom());
    p.lineTo (r.getX() + cut, r.getBottom());
    p.lineTo (r.getX(), r.getBottom() - cut);
    p.closeSubPath();
    return p;
}

juce::Path arc (juce::Point<float> c, float r, float from, float to)
{
    juce::Path p;
    p.addCentredArc (c.x, c.y, r, r, 0.0f, from, to, true);
    return p;
}
}

juce::Font theme::display (float h, float k) { static auto t = face (BinaryData::Orbitron700_ttf, BinaryData::Orbitron700_ttfSize); return make (t, h, k); }
juce::Font theme::heavy (float h, float k)   { static auto t = face (BinaryData::Orbitron900_ttf, BinaryData::Orbitron900_ttfSize); return make (t, h, k); }
juce::Font theme::body (float h)             { static auto t = face (BinaryData::Rajdhani600_ttf, BinaryData::Rajdhani600_ttfSize); return make (t, h, 0.04f); }
juce::Font theme::mono (float h)             { static auto t = face (BinaryData::ShareTechMono_ttf, BinaryData::ShareTechMono_ttfSize); return make (t, h, 0.0f); }

juce::Point<float> theme::polar (juce::Point<float> c, float radius, float angle)
{
    return { c.x + radius * std::sin (angle), c.y - radius * std::cos (angle) };
}

void theme::strokeGlow (juce::Graphics& g, const juce::Path& p, juce::Colour colour, float width, float strength)
{
    const juce::PathStrokeType::EndCapStyle cap = juce::PathStrokeType::rounded;
    g.setColour (colour.withAlpha (0.10f * strength));
    g.strokePath (p, juce::PathStrokeType (width * 4.5f, juce::PathStrokeType::curved, cap));
    g.setColour (colour.withAlpha (0.22f * strength));
    g.strokePath (p, juce::PathStrokeType (width * 2.4f, juce::PathStrokeType::curved, cap));
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, cap));
}

void theme::drawGlass (juce::Graphics& g, juce::Rectangle<float> r, float cut)
{
    const auto shape = cutCorner (r, cut);
    g.setGradientFill ({ juce::Colours::white.withAlpha (0.055f), r.getX(), r.getY(), juce::Colours::white.withAlpha (0.012f), r.getX(), r.getBottom(), false });
    g.fillPath (shape);
    g.setColour (purple.withAlpha (0.32f));
    g.strokePath (shape, juce::PathStrokeType (1.0f));
    // luminous top edge, cyan fading into purple
    g.setGradientFill ({ cyan.withAlpha (0.9f), r.getX(), r.getY(), purple.withAlpha (0.0f), r.getX() + r.getWidth() * 0.75f, r.getY(), false });
    g.fillRect (r.getX(), r.getY(), r.getWidth() - cut, 1.5f);
    g.setGradientFill ({ cyan.withAlpha (0.10f), r.getX(), r.getY(), cyan.withAlpha (0.0f), r.getX(), r.getY() + 26.0f, false });
    g.fillRect (r.getX(), r.getY(), r.getWidth() - cut, 26.0f);
}

void theme::drawBrackets (juce::Graphics& g, juce::Rectangle<float> r, float len, juce::Colour colour)
{
    g.setColour (colour);
    for (int i = 0; i < 4; ++i)
    {
        const float x = i % 2 == 0 ? r.getX() : r.getRight(), y = i < 2 ? r.getY() : r.getBottom();
        const float dx = i % 2 == 0 ? len : -len, dy = i < 2 ? len : -len;
        g.drawLine (x, y, x + dx, y, 1.5f);
        g.drawLine (x, y, x, y + dy, 1.5f);
    }
}

void theme::drawWindow (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (juce::Colour (0xff070512).withAlpha (0.85f));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (purple.withAlpha (0.28f));
    g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
}

void FutureLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                          float startAngle, float endAngle, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
    const auto c = area.getCentre();
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool hot = s.isMouseOverOrDragging() || s.hasKeyboardFocus (false);
    const auto valueText = s.getTextFromValue (s.getValue());

    if (s.getProperties()["kind"].toString() == "encoder")
    {
        const float R = size * 0.5f - 6.0f;

        // slow outer tick ring
        for (int i = 0; i < 72; ++i)
        {
            const float a = 2.0f * pi * (float) i / 72.0f + phase * 0.10f;
            g.setColour (theme::lilac.withAlpha (i % 6 == 0 ? 0.55f : 0.2f));
            g.drawLine ({ theme::polar (c, R - (i % 6 == 0 ? 7.0f : 4.0f), a), theme::polar (c, R, a) }, 1.0f);
        }
        // segmented value arc
        constexpr int segs = 54;
        const float ar = R - 18.0f, step = (endAngle - startAngle) / (float) segs;
        for (int i = 0; i < segs; ++i)
        {
            const float f = (float) i / (float) (segs - 1);
            const bool on = f <= pos + 0.001f;
            const auto seg = arc (c, ar, startAngle + step * ((float) i + 0.14f), startAngle + step * ((float) i + 0.86f));
            const auto colour = theme::cyan.interpolatedWith (theme::purple, f);
            if (on)
            {
                g.setColour (colour.withAlpha (0.16f + 0.14f * glow));
                g.strokePath (seg, juce::PathStrokeType (20.0f));
                g.setColour (colour.interpolatedWith (juce::Colours::white, 0.15f * glow));
            }
            else
                g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.strokePath (seg, juce::PathStrokeType (10.0f));
        }
        // counter-rotating inner arcs
        for (int i = 0; i < 3; ++i)
        {
            const float a = -phase * 0.35f + 2.0f * pi * (float) i / 3.0f;
            g.setColour (theme::cyan.withAlpha (0.45f));
            g.strokePath (arc (c, R - 34.0f, a, a + 1.1f), juce::PathStrokeType (1.4f));
        }
        g.setColour (theme::purple.withAlpha (0.45f));
        g.drawEllipse (c.x - (R - 40.0f), c.y - (R - 40.0f), (R - 40.0f) * 2.0f, (R - 40.0f) * 2.0f, 1.0f);

        // core
        const float cr = R - 44.0f;
        g.setGradientFill ({ theme::purple.withAlpha (0.20f + 0.30f * glow), c.x, c.y, theme::core, c.x, c.y + cr, true });
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f);
        const auto box = juce::Rectangle<float> (c.x - cr, c.y - 30.0f, cr * 2.0f, 48.0f);
        g.setFont (theme::heavy (valueText.length() > 3 ? 30.0f : 44.0f, 0.0f));
        g.setColour (theme::purple.withAlpha (0.55f * glow));
        g.drawText (valueText, box.translated (0.0f, 2.0f), juce::Justification::centred);
        g.setColour (hot ? juce::Colours::white : theme::pale);
        g.drawText (valueText, box, juce::Justification::centred);
        g.setColour (theme::lilac);
        g.setFont (theme::display (9.5f, 0.4f));
        g.drawText (s.getProperties()["caption"].toString(), juce::Rectangle<float> (c.x - cr, c.y + 22.0f, cr * 2.0f, 12.0f), juce::Justification::centred);

        const auto dot = theme::polar (c, ar, angle);
        g.setColour (juce::Colours::white);
        g.fillEllipse (dot.x - 3.0f, dot.y - 3.0f, 6.0f, 6.0f);
        if (s.hasKeyboardFocus (false))
        {
            g.setColour (theme::cyan);
            g.drawEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f, 1.5f);
        }
        return;
    }

    // light-ring knob
    const float R = size * 0.5f - 5.0f;
    g.setColour (juce::Colours::white.withAlpha (0.09f));
    g.strokePath (arc (c, R, startAngle, endAngle), juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const bool bipolar = (bool) s.getProperties()["bipolar"];
    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (std::abs (angle - from) > 0.02f)
    {
        const auto colour = hot ? theme::cyan : theme::purple.interpolatedWith (theme::cyan, 0.25f);
        theme::strokeGlow (g, arc (c, R, juce::jmin (from, angle), juce::jmax (from, angle)), colour, 3.0f, 0.8f + 0.4f * glow);
    }
    const float ir = R - 8.0f;
    g.setGradientFill ({ juce::Colour (0xff1a1630), c.x, c.y - ir * 0.4f, theme::core, c.x, c.y + ir, true });
    g.fillEllipse (c.x - ir, c.y - ir, ir * 2.0f, ir * 2.0f);
    g.setColour (theme::purple.withAlpha (hot ? 0.8f : 0.4f));
    g.drawEllipse (c.x - ir, c.y - ir, ir * 2.0f, ir * 2.0f, 1.0f);
    g.setColour (juce::Colours::white);
    g.drawLine ({ theme::polar (c, ir - 7.0f, angle), theme::polar (c, ir - 1.0f, angle) }, 2.2f);
    g.setColour (hot ? theme::cyan : theme::pale);
    g.setFont (theme::mono (size < 70.0f ? 12.5f : 14.5f));
    g.drawText (valueText, area, juce::Justification::centred);
    if (s.hasKeyboardFocus (false))
    {
        g.setColour (theme::cyan);
        g.drawEllipse (c.x - R - 3.0f, c.y - R - 3.0f, R * 2.0f + 6.0f, R * 2.0f + 6.0f, 1.2f);
    }
}

void FutureLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const bool lamp = (bool) b.getProperties()["lamp"];
    const bool on = b.getToggleState();
    const auto shape = cutCorner (r, lamp ? 14.0f : 7.0f);
    if (lamp)
    {
        const float level = 0.5f + 0.5f * glow;
        g.setColour (theme::purple.withAlpha (0.22f * level));
        g.fillPath (cutCorner (r.expanded (5.0f), 16.0f));
        g.setGradientFill ({ theme::purple.interpolatedWith (theme::cyan, 0.25f).withMultipliedBrightness (0.8f + 0.3f * level), r.getX(), r.getY(),
                             theme::violet.darker (0.4f), r.getRight(), r.getBottom(), false });
        g.fillPath (shape);
        g.setColour (juce::Colours::white.withAlpha (down ? 0.15f : 0.55f));
        g.strokePath (shape, juce::PathStrokeType (1.2f));
    }
    else
    {
        const auto accent = on ? theme::amber : theme::purple;
        g.setColour (on ? theme::amber.withAlpha (0.14f) : juce::Colours::white.withAlpha (highlighted ? 0.09f : 0.04f));
        g.fillPath (shape);
        g.setColour (accent.withAlpha (on || highlighted ? 0.95f : 0.5f));
        g.strokePath (shape, juce::PathStrokeType (1.0f));
    }
    if (b.hasKeyboardFocus (true))
    {
        g.setColour (theme::cyan);
        g.strokePath (shape, juce::PathStrokeType (2.0f));
    }
}

void FutureLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool lamp = (bool) b.getProperties()["lamp"];
    g.setColour (lamp ? juce::Colours::white : b.getToggleState() ? theme::amber : theme::text);
    g.setFont (lamp ? theme::heavy (18.0f, 0.3f) : theme::display (11.0f, 0.15f));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}

// ---------------------------------------------------------------- SegmentSelect

SegmentSelect::SegmentSelect (juce::RangedAudioParameter& param, juce::StringArray names)
    : items (std::move (names)),
      attachment (param, [this] (float v) { selected = juce::roundToInt (v); repaint(); })
{
    setWantsKeyboardFocus (true);
    attachment.sendInitialUpdate();
}

void SegmentSelect::paint (juce::Graphics& g)
{
    const float w = (float) getWidth() / (float) items.size();
    for (int i = 0; i < items.size(); ++i)
    {
        const auto r = juce::Rectangle<float> ((float) i * w, 0.0f, w, (float) getHeight()).reduced (1.5f, 1.0f);
        const bool on = i == selected;
        if (on)
        {
            g.setColour (theme::cyan.withAlpha (0.12f));
            g.fillRoundedRectangle (r.expanded (2.0f), 4.0f);
            g.setColour (theme::cyan.withAlpha (0.20f));
            g.fillRoundedRectangle (r, 3.0f);
        }
        g.setColour (on ? theme::cyan : juce::Colours::white.withAlpha (0.14f));
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
        g.setColour (on ? juce::Colours::white : theme::muted);
        g.setFont (theme::mono (12.5f));
        g.drawText (items[i], r, juce::Justification::centred);
    }
    if (hasKeyboardFocus (false))
    {
        g.setColour (theme::cyan);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 4.0f, 1.0f);
    }
}

void SegmentSelect::choose (int index)
{
    attachment.setValueAsCompleteGesture ((float) juce::jlimit (0, items.size() - 1, index));
}

void SegmentSelect::mouseDown (const juce::MouseEvent& e)
{
    choose (e.x * items.size() / juce::jmax (1, getWidth()));
}

bool SegmentSelect::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::leftKey)  { choose (selected - 1); return true; }
    if (k == juce::KeyPress::rightKey) { choose (selected + 1); return true; }
    return false;
}
