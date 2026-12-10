#include "Console.h"

ConsoleEditor::ConsoleEditor (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& s, int width, int height)
    : AudioProcessorEditor (p), state (s)
{
    setLookAndFeel (&lnf);
    setSize (width, height);
    plate = juce::Image (juce::Image::ARGB, width, height, true);
    startTimerHz (fps);
}

ConsoleEditor::~ConsoleEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ConsoleEditor::tick()
{
    lnf.phase += 1.0f / (float) fps;
    advance();
    repaint();
}

ConsoleEditor::Knob& ConsoleEditor::addKnob (const juce::String& id, const juce::String& text, int cx, int y, int size,
                                             Formatter format, bool bipolar, const juce::String& kind)
{
    auto* k = knobs.add (new Knob());
    k->id = id;
    k->label = text;
    auto& s = k->slider;
    s.setName (id);
    s.setTitle (text.isNotEmpty() ? text : id);
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (pi * 1.25f, pi * 2.75f, true);
    s.setWantsKeyboardFocus (true);
    s.getProperties().set ("kind", kind);
    s.getProperties().set ("bipolar", bipolar);
    if (kind == "encoder")
        s.getProperties().set ("caption", text);
    s.setBounds (cx - size / 2, y, size, size);
    addAndMakeVisible (s);
    auto* param = state.getParameter (id);
    jassert (param != nullptr);
    k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, s);
    if (format == nullptr)
        format = [] (double v) { return juce::String (juce::roundToInt (v)); };
    s.textFromValueFunction = format; // after the attachment, which installs its own
    s.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    return *k;
}

void ConsoleEditor::addSelector (const juce::String& id, const juce::String& text, juce::Rectangle<int> bounds)
{
    auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (id));
    jassert (choice != nullptr);
    auto* s = selectors.add (new Selector());
    s->label = text;
    s->control = std::make_unique<SegmentSelect> (*choice, choice->choices);
    s->control->setTitle (text);
    s->control->setBounds (bounds);
    addAndMakeVisible (*s->control);
}

ConsoleEditor::Toggle& ConsoleEditor::addToggle (const juce::String& id, const juce::String& text, juce::Rectangle<int> bounds)
{
    auto* t = toggles.add (new Toggle());
    t->button.setButtonText (text);
    t->button.setClickingTogglesState (true);
    t->button.setBounds (bounds);
    addAndMakeVisible (t->button);
    t->attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, id, t->button);
    return *t;
}

void ConsoleEditor::label (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> r, juce::Colour colour, juce::Justification just)
{
    g.setColour (colour);
    g.setFont (theme::display (10.0f, 0.16f));
    g.drawText (text, r, just);
}

void ConsoleEditor::drawBackdrop (juce::Graphics& g, const juce::String& name, const juce::String& subtitle, const juce::String& model,
                                  juce::Colour accent, juce::Point<float> glow)
{
    const float w = (float) getWidth(), h = (float) getHeight();
    g.setGradientFill ({ theme::ground, 0.0f, 0.0f, theme::groundLow, 0.0f, h, false });
    g.fillAll();
    g.setGradientFill ({ accent.withAlpha (0.16f), glow.x, glow.y, accent.withAlpha (0.0f), glow.x, glow.y + 380.0f, true });
    g.fillAll();
    g.setColour (juce::Colours::white.withAlpha (0.045f));
    for (int y = 12; y < getHeight(); y += 24)
        for (int x = 12; x < getWidth(); x += 24)
            g.fillRect ((float) x, (float) y, 1.2f, 1.2f);
    for (float y : { 0.0f, h - 2.0f })
    {
        juce::ColourGradient edge (accent.withAlpha (0.0f), 0.0f, y, accent.withAlpha (0.0f), w, y, false);
        edge.addColour (0.3, accent.withAlpha (0.9f));
        edge.addColour (0.7, theme::purple.interpolatedWith (theme::cyan, 0.5f).withAlpha (0.9f));
        g.setGradientFill (edge);
        g.fillRect (0.0f, y, w, 2.0f);
    }
    theme::drawBrackets (g, juce::Rectangle<float> (14.0f, 12.0f, w - 28.0f, h - 24.0f), 22.0f, theme::cyan.withAlpha (0.7f));

    g.setFont (theme::heavy (27.0f, 0.3f));
    const float nameWidth = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), name);
    for (float spread : { 3.0f, 1.5f })
    {
        g.setColour (accent.withAlpha (0.32f));
        g.drawText (name, juce::Rectangle<float> (56.0f - spread, 18.0f, 420.0f, 42.0f), juce::Justification::centredLeft);
        g.drawText (name, juce::Rectangle<float> (56.0f + spread, 18.0f, 420.0f, 42.0f), juce::Justification::centredLeft);
    }
    g.setColour (juce::Colours::white);
    g.drawText (name, 56, 18, 420, 42, juce::Justification::centredLeft);
    g.setColour (theme::muted);
    g.setFont (theme::body (14.0f).withExtraKerningFactor (0.22f));
    const int sx = 56 + (int) nameWidth + 44;
    const float subWidth = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), subtitle);
    g.drawText (subtitle, sx, 20, 400, 38, juce::Justification::centredLeft);
    label (g, model, { sx + (int) subWidth + 16, 20, 80, 38 }, theme::cyan, juce::Justification::centredLeft);
    g.setGradientFill ({ accent.withAlpha (0.6f), 56.0f, 64.0f, accent.withAlpha (0.0f), w - 56.0f, 64.0f, false });
    g.fillRect (56.0f, 64.0f, w - 112.0f, 1.0f);
}

void ConsoleEditor::drawModule (juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& title, const juce::String& kind)
{
    const auto r = bounds.toFloat();
    theme::drawGlass (g, r);
    g.setColour (theme::cyan);
    g.fillRect (r.getX() + 14.0f, r.getY() + 16.0f, 3.0f, 12.0f);
    g.setColour (juce::Colours::white);
    g.setFont (theme::display (14.0f, 0.22f));
    g.drawText (title, r.withTrimmedLeft (26.0f).withHeight (44.0f), juce::Justification::centredLeft);
    g.setColour (theme::muted);
    g.setFont (theme::body (11.5f).withExtraKerningFactor (0.08f));
    g.drawText (kind, r.withTrimmedRight (22.0f).withHeight (44.0f), juce::Justification::centredRight);
}

void ConsoleEditor::drawControlLabels (juce::Graphics& g)
{
    for (auto* k : knobs)
        if (k->label.isNotEmpty() && k->slider.getProperties()["kind"].toString() != "encoder")
            label (g, k->label, { k->slider.getBounds().getCentreX() - 50, k->slider.getBottom() + 3, 100, 13 });
    for (auto* s : selectors)
        label (g, s->label, s->control->getBounds().translated (0, -16).withHeight (13), theme::lilac, juce::Justification::centredLeft);
}

void ConsoleEditor::drawMeter (juce::Graphics& g, juce::Rectangle<float> bar, float level, float hold, bool down)
{
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillRoundedRectangle (bar, 2.0f);
    if (level > 0.005f)
    {
        const float h = bar.getHeight() * juce::jlimit (0.0f, 1.0f, level);
        const auto fill = down ? bar.withHeight (h) : bar.withTop (bar.getBottom() - h);
        if (down)
            g.setColour (theme::amber);
        else
        {
            juce::ColourGradient grad (theme::purple, 0.0f, bar.getBottom(), theme::red, 0.0f, bar.getY(), false);
            grad.addColour (0.55, theme::cyan);
            grad.addColour (0.86, theme::amber);
            g.setGradientFill (grad);
        }
        g.fillRoundedRectangle (fill, 2.0f);
    }
    const float y = down ? bar.getY() + bar.getHeight() * hold : bar.getBottom() - bar.getHeight() * hold;
    g.setColour (juce::Colours::white.withAlpha (0.85f));
    g.fillRect (bar.getX() - 1.0f, y - 1.0f, bar.getWidth() + 2.0f, 1.5f);
}
