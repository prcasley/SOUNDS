#include "PluginEditor.h"

namespace
{
constexpr int W = 1120, H = 700, headerH = 56, rackH = 190, specH = 54, leftW = 220, rightW = 240;
constexpr int fps = 30;
constexpr float pi = juce::MathConstants<float>::pi;

juce::String formatValue (const juce::String& id, double v)
{
    if (id == "tilt" || id == "ceiling") return (v > 0.0 ? "+" : "") + juce::String (v, 1);
    if (id == "target")                  return juce::String (v, 1);
    return juce::String (juce::roundToInt (v)) + (id == "power" ? "" : "%");
}
}

juce::Font theme::display (float height, float kerning)
{
    return juce::Font (juce::FontOptions().withHeight (height).withStyle ("Bold")).withExtraKerningFactor (kerning);
}
juce::Font theme::body (float height) { return juce::Font (juce::FontOptions().withHeight (height)); }
juce::Font theme::mono (float height)
{
    return juce::Font (juce::FontOptions().withName (juce::Font::getDefaultMonospacedFontName()).withHeight (height));
}

void MonarchLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                           float startAngle, float endAngle, juce::Slider& s)
{
    if (s.getName() == "power")
        return; // the orb paints itself; the slider is only the drag surface

    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    const auto centre = area.getCentre();
    const float radius = size * 0.5f - 5.0f;

    juce::Path trackArc, valueArc;
    trackArc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
    valueArc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, startAngle + pos * (endAngle - startAngle), true);
    const juce::PathStrokeType stroke (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (theme::track);
    g.strokePath (trackArc, stroke);
    g.setColour (s.isMouseOverOrDragging() ? theme::lilac : theme::purple);
    g.strokePath (valueArc, stroke);

    const float inner = radius - 9.0f;
    g.setColour (theme::well);
    g.fillEllipse (centre.x - inner, centre.y - inner, inner * 2.0f, inner * 2.0f);
    g.setColour (theme::purple.withAlpha (0.35f));
    g.drawEllipse (centre.x - inner, centre.y - inner, inner * 2.0f, inner * 2.0f, 1.0f);

    g.setColour (theme::pale);
    g.setFont (theme::mono (15.0f));
    g.drawText (s.getTextFromValue (s.getValue()), area, juce::Justification::centred);

    if (s.hasKeyboardFocus (false))
    {
        g.setColour (theme::cyan);
        g.drawEllipse (centre.x - radius - 4.0f, centre.y - radius - 4.0f, radius * 2.0f + 8.0f, radius * 2.0f + 8.0f, 1.5f);
    }
}

MonarchEditor::MonarchEditor (MonarchProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);

    auto setup = [this] (Knob& k, const juce::String& id, const juce::String& label, const juce::String& caption)
    {
        k.label = label;
        k.caption = caption;
        k.slider.setName (id);
        k.slider.setTitle (label);
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.slider.setRotaryParameters (pi * 1.25f, pi * 2.75f, true);
        k.slider.setWantsKeyboardFocus (true);
        addAndMakeVisible (k.slider);
        k.attachment = std::make_unique<Attachment> (proc.apvts, id, k.slider);
        k.slider.textFromValueFunction = [id] (double v) { return formatValue (id, v); };
        k.slider.setDoubleClickReturnValue (true, proc.apvts.getParameter (id)->convertFrom0to1 (proc.apvts.getParameter (id)->getDefaultValue()));
    };

    setup (power, "power", "POWER", "");
    setup (target, "target", "TARGET", "LUFS");
    setup (rack[0], "tilt", "TILT", "Tone balance");
    setup (rack[1], "glue", "GLUE", "Compression");
    setup (rack[2], "aura", "AURA", "Saturation");
    setup (rack[3], "width", "WIDTH", "Stereo spread");
    setup (rack[4], "ceiling", "CEILING", "Limiter");

    for (auto* b : { &arise, &bypass })
    {
        b->setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        b->setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        addAndMakeVisible (*b);
    }
    arise.setColour (juce::TextButton::buttonColourId, theme::violet);
    arise.onClick = [this] { startArise(); };
    bypass.setClickingTogglesState (true);
    bypass.setColour (juce::TextButton::buttonColourId, theme::panel);
    bypass.setColour (juce::TextButton::buttonOnColourId, theme::violet);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "bypass", bypass);

    setSize (W, H);
    startTimerHz (fps);
}

MonarchEditor::~MonarchEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MonarchEditor::resized()
{
    const int mainH = H - headerH - rackH - specH;
    const auto centre = juce::Rectangle<int> (leftW, headerH, W - leftW - rightW, mainH);
    power.slider.setBounds (centre.withSizeKeepingCentre (270, 270).translated (0, -44));
    arise.setBounds (centre.withSizeKeepingCentre (200, 48).withY (headerH + mainH - 96));
    bypass.setBounds (W - 24 - 110, 10, 110, 36);
    target.slider.setBounds (W - rightW + 24, headerH + mainH - 108, 84, 84);

    const int gap = 12, cardW = (W - 48 - gap * 4) / 5;
    for (int i = 0; i < 5; ++i)
        rack[(size_t) i].slider.setBounds (24 + i * (cardW + gap) + (cardW - 84) / 2, H - rackH + 46, 84, 84);
}

void MonarchEditor::startArise()
{
    if (proc.lufs.load() < -60.0f)
    {
        status = "No signal yet. Play the loudest part of the track, then press ARISE.";
        return;
    }
    // Set a sensible chain, then steer POWER toward the loudness target for a few seconds.
    auto set = [this] (const char* id, float value)
    {
        auto* param = proc.apvts.getParameter (id);
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (value));
        param->endChangeGesture();
    };
    set ("glue", 45.0f);
    set ("aura", 22.0f);
    set ("width", 110.0f);
    set ("ceiling", -1.0f);
    ariseFrames = fps * 9 + 1;
    status = "Listening and setting the chain...";
}

void MonarchEditor::tick()
{
    phase += 1.0f / (float) fps;
    auto smooth = [] (float& shown, float value, float up, float down) { shown += (value - shown) * (value > shown ? up : down); };

    for (int c = 0; c < 2; ++c)
        smooth (meterIn[c], juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (proc.inPeak[c].load(), -60.0f) + 60.0f) / 60.0f), 0.6f, 0.12f);
    smooth (shownLufs, proc.lufs.load(), 0.3f, 0.3f);
    smooth (shownPeak, proc.outPeakDb.load(), 0.7f, 0.08f);
    smooth (shownGr, proc.reductionDb.load(), 0.6f, 0.1f);
    smooth (energy, juce::jlimit (0.0f, 1.0f, (proc.outPeakDb.load() + 40.0f) / 40.0f), 0.5f, 0.08f);
    updateSpectrum();

    if (ariseFrames > 0)
    {
        // Every 1.5 s, once the loudness reading has caught up, move POWER by the remaining gap.
        --ariseFrames;
        auto* param = proc.apvts.getParameter ("power");
        const float lufs = proc.lufs.load();
        const float targetLufs = proc.apvts.getRawParameterValue ("target")->load();
        if (lufs > -60.0f && ariseFrames % (fps * 3 / 2) == 0 && ariseFrames > 0)
        {
            const float powerPerDb = 100.0f / MonarchProcessor::maxDriveDb;
            const float current = proc.apvts.getRawParameterValue ("power")->load();
            const float next = juce::jlimit (0.0f, 100.0f, current + (targetLufs - lufs) * powerPerDb);
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 (next));
            param->endChangeGesture();
        }
        if (ariseFrames == 0)
            status = std::abs (targetLufs - lufs) < 1.0f ? "Mastered to target. Every knob stays yours to move."
                                                         : "Closest I can get to the target. Try a lower TARGET or a louder mix.";
    }
    repaint();
}

void MonarchEditor::updateSpectrum()
{
    if (proc.pullSpectrumBlock (fftData.data()))
    {
        std::fill (fftData.begin() + MonarchProcessor::fftSize, fftData.end(), 0.0f);
        window.multiplyWithWindowingTable (fftData.data(), (size_t) MonarchProcessor::fftSize);
        fft.performFrequencyOnlyForwardTransform (fftData.data());
        const float nyquistBins = (float) MonarchProcessor::fftSize * 0.5f;
        for (int i = 0; i < numBars; ++i)
        {
            // log-spaced bands from ~30 Hz upward
            const int lo = (int) (2.0f * std::pow (nyquistBins / 2.5f, (float) i / (float) numBars));
            const int hi = juce::jmax (lo + 1, (int) (2.0f * std::pow (nyquistBins / 2.5f, (float) (i + 1) / (float) numBars)));
            float peak = 0.0f;
            for (int b = lo; b < hi && b < (int) nyquistBins; ++b)
                peak = juce::jmax (peak, fftData[(size_t) b]);
            const float db = juce::Decibels::gainToDecibels (peak / nyquistBins, -72.0f) + 3.0f * (float) i / (float) numBars * 4.0f;
            const float level = juce::jlimit (0.0f, 1.0f, (db + 72.0f) / 66.0f);
            bars[(size_t) i] = juce::jmax (level, bars[(size_t) i]);
        }
    }
    for (auto& b : bars)
        b *= 0.9f;
}

juce::String MonarchEditor::rank() const
{
    if (shownLufs < -60.0f) return "-";
    const float off = std::abs (shownLufs - proc.apvts.getRawParameterValue ("target")->load());
    return off <= 0.75f ? "S" : off <= 2.0f ? "A" : off <= 3.5f ? "B" : off <= 5.5f ? "C" : off <= 8.0f ? "D" : "E";
}

void MonarchEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::ground);
    const float mainH = (float) (H - headerH - rackH - specH);
    paintHeader (g);
    paintInput (g, { 0.0f, (float) headerH, (float) leftW, mainH });
    paintOrb (g, { (float) leftW, (float) headerH, (float) (W - leftW - rightW), mainH });
    paintOutput (g, { (float) (W - rightW), (float) headerH, (float) rightW, mainH });
    paintSpectrum (g, { 24.0f, (float) headerH + mainH, (float) W - 48.0f, (float) specH });
    paintRack (g);
}

void MonarchEditor::paintHeader (juce::Graphics& g)
{
    g.setColour (theme::purple.withAlpha (0.35f + 0.15f * std::sin (phase * 1.8f)));
    g.setFont (theme::display (23.0f, 0.3f));
    g.drawText ("MONARCH", 23, 0, 240, headerH, juce::Justification::centredLeft);
    g.setColour (theme::pale);
    g.setFont (theme::display (22.0f, 0.32f));
    g.drawText ("MONARCH", 24, 0, 240, headerH, juce::Justification::centredLeft);
    g.setColour (theme::muted);
    g.setFont (theme::body (15.0f).withExtraKerningFactor (0.2f));
    g.drawText ("SHADOW MASTERING", 236, 0, 260, headerH, juce::Justification::centredLeft);
    g.setColour (theme::border);
    g.fillRect (0, headerH - 1, W, 1);
}

void MonarchEditor::paintInput (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (theme::hairline);
    g.fillRect (r.getRight() - 1.0f, r.getY(), 1.0f, r.getHeight());
    g.setColour (theme::lilac);
    g.setFont (theme::display (13.0f));
    g.drawText ("INPUT", r.reduced (24.0f).removeFromTop (18.0f), juce::Justification::centredLeft);

    auto meters = r.reduced (24.0f).withTrimmedTop (34.0f).withTrimmedBottom (28.0f);
    for (int c = 0; c < 2; ++c)
    {
        auto bar = juce::Rectangle<float> (r.getCentreX() - 27.0f + (float) c * 32.0f, meters.getY(), 22.0f, meters.getHeight());
        g.setColour (juce::Colour (0xff0d1020));
        g.fillRoundedRectangle (bar, 4.0f);
        auto fill = bar.withTop (bar.getBottom() - bar.getHeight() * meterIn[c]);
        g.setGradientFill ({ theme::cyan, bar.getX(), bar.getY(), theme::violet, bar.getX(), bar.getBottom(), false });
        g.fillRoundedRectangle (fill, 4.0f);
        g.setColour (theme::muted);
        g.setFont (theme::mono (14.0f));
        g.drawText (c == 0 ? "L" : "R", bar.withY (bar.getBottom() + 6.0f).withHeight (18.0f), juce::Justification::centred);
    }
}

void MonarchEditor::paintOrb (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto c = power.slider.getBounds().toFloat().getCentre();
    const float breathe = 0.5f + 0.5f * std::sin (phase * 2.0f * pi / 3.4f);
    const float glow = juce::jlimit (0.0f, 1.0f, 0.25f + 0.35f * breathe + 0.5f * energy);

    // aura behind the orb
    juce::ColourGradient aura (theme::purple.withAlpha (0.32f * glow + 0.08f), c.x, c.y, theme::purple.withAlpha (0.0f), c.x, c.y + 300.0f, true);
    aura.addColour (0.45, juce::Colour (0xff3b82f6).withAlpha (0.10f * glow));
    g.setGradientFill (aura);
    g.fillRect (r);

    // rising motes
    for (int i = 0; i < 9; ++i)
    {
        const float life = std::fmod (phase / 4.5f + (float) i * 0.37f, 1.0f);
        const float x = r.getX() + r.getWidth() * (0.08f + 0.105f * (float) i) + 8.0f * std::sin (phase + (float) i);
        const float y = r.getBottom() - 20.0f - life * (r.getHeight() - 40.0f);
        const float alpha = std::sin (life * pi) * (0.4f + 0.6f * energy);
        g.setColour (theme::lilac.withAlpha (alpha));
        g.fillEllipse (x, y, 4.0f, 4.0f);
        g.setColour (theme::purple.withAlpha (alpha * 0.35f));
        g.fillEllipse (x - 3.0f, y - 3.0f, 10.0f, 10.0f);
    }

    // rotating dashed ring
    juce::Path ring, dashed;
    ring.addEllipse (c.x - 134.0f, c.y - 134.0f, 268.0f, 268.0f);
    const float dashes[] = { 9.0f, 9.0f };
    juce::PathStrokeType (2.0f).createDashedStroke (dashed, ring, dashes, 2);
    g.setColour (juce::Colour (0xffa78bfa).withAlpha (0.45f));
    g.fillPath (dashed, juce::AffineTransform::rotation (phase * 2.0f * pi / 40.0f * (1.0f + 3.0f * energy), c.x, c.y));

    // power arc
    const float start = pi * 1.25f, end = pi * 2.75f;
    const float pos = (float) power.slider.valueToProportionOfLength (power.slider.getValue());
    juce::Path trackArc, valueArc;
    trackArc.addCentredArc (c.x, c.y, 114.0f, 114.0f, 0.0f, start, end, true);
    valueArc.addCentredArc (c.x, c.y, 114.0f, 114.0f, 0.0f, start, start + pos * (end - start), true);
    const juce::PathStrokeType stroke (13.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (juce::Colour (0xff1a1430));
    g.strokePath (trackArc, stroke);
    g.setGradientFill ({ theme::cyan, c.x - 114.0f, c.y + 80.0f, theme::purple, c.x + 114.0f, c.y - 40.0f, false });
    g.strokePath (valueArc, stroke);

    // well with breathing rim
    for (int i = 4; i >= 1; --i)
    {
        const float grow = (float) i * 5.0f * glow;
        g.setColour (theme::purple.withAlpha (0.10f * glow));
        g.fillEllipse (c.x - 100.0f - grow, c.y - 100.0f - grow, 200.0f + grow * 2.0f, 200.0f + grow * 2.0f);
    }
    g.setColour (theme::well);
    g.fillEllipse (c.x - 100.0f, c.y - 100.0f, 200.0f, 200.0f);
    g.setGradientFill ({ theme::purple.withAlpha (0.0f), c.x, c.y, theme::purple.withAlpha (0.30f * glow + 0.08f), c.x, c.y + 100.0f, true });
    g.fillEllipse (c.x - 100.0f, c.y - 100.0f, 200.0f, 200.0f);
    if (power.slider.hasKeyboardFocus (false))
    {
        g.setColour (theme::cyan);
        g.drawEllipse (c.x - 100.0f, c.y - 100.0f, 200.0f, 200.0f, 1.5f);
    }

    const auto number = juce::String (juce::roundToInt (power.slider.getValue()));
    g.setColour (theme::purple.withAlpha (0.5f * glow));
    g.setFont (theme::display (72.0f, 0.02f));
    g.drawText (number, juce::Rectangle<float> (c.x - 99.0f, c.y - 52.0f, 200.0f, 76.0f), juce::Justification::centred);
    g.setColour (theme::pale);
    g.setFont (theme::display (70.0f, 0.02f));
    g.drawText (number, juce::Rectangle<float> (c.x - 100.0f, c.y - 52.0f, 200.0f, 76.0f), juce::Justification::centred);
    g.setColour (theme::lilac);
    g.setFont (theme::display (13.0f, 0.4f));
    g.drawText ("POWER", juce::Rectangle<float> (c.x - 100.0f, c.y + 30.0f, 200.0f, 18.0f), juce::Justification::centred);

    g.setColour (theme::muted);
    g.setFont (theme::body (15.0f));
    g.drawText (status, r.withTop (r.getBottom() - 38.0f).reduced (16.0f, 0.0f), juce::Justification::centred);
}

void MonarchEditor::paintOutput (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (theme::hairline);
    g.fillRect (r.getX(), r.getY(), 1.0f, r.getHeight());
    auto col = r.reduced (24.0f);
    g.setColour (theme::lilac);
    g.setFont (theme::display (13.0f));
    g.drawText ("OUTPUT", col.removeFromTop (24.0f), juce::Justification::centredLeft);

    auto row = [&] (const juce::String& label, const juce::String& value, const juce::String& unit)
    {
        auto line = col.removeFromTop (42.0f);
        g.setColour (theme::muted);
        g.setFont (theme::body (13.0f).withExtraKerningFactor (0.15f));
        g.drawText (label, line, juce::Justification::centredLeft);
        g.setFont (theme::mono (12.0f));
        g.drawText (unit, line.removeFromRight (36.0f), juce::Justification::centredRight);
        g.setColour (theme::text);
        g.setFont (theme::mono (20.0f));
        g.drawText (value, line, juce::Justification::centredRight);
        g.setColour (theme::hairline);
        g.fillRect (col.getX(), line.getBottom(), col.getWidth(), 1.0f);
    };
    const bool silent = shownLufs < -60.0f;
    row ("LOUDNESS", silent ? "--.-" : juce::String (shownLufs, 1), "LUFS");
    row ("PEAK", shownPeak < -60.0f ? "--.-" : juce::String (shownPeak, 1), "dB");
    row ("REDUCTION", juce::String (shownGr, 1), "dB");

    // bottom strip: target knob on the left, rank on the right
    auto bottom = r.withTop (target.slider.getBounds().toFloat().getY() - 22.0f).reduced (24.0f, 0.0f);
    g.setColour (theme::muted);
    g.setFont (theme::body (13.0f).withExtraKerningFactor (0.15f));
    g.drawText ("TARGET", bottom.withHeight (18.0f).withWidth (84.0f), juce::Justification::centred);
    auto rankArea = bottom.withTrimmedLeft (96.0f);
    g.drawText ("MIX RANK", rankArea.withHeight (18.0f), juce::Justification::centred);
    g.setColour (theme::cyan.withAlpha (0.35f + 0.2f * std::sin (phase * 2.2f)));
    g.setFont (theme::display (74.0f, 0.0f));
    g.drawText (rank(), rankArea.withTrimmedTop (22.0f).withHeight (84.0f).translated (1.0f, 1.0f), juce::Justification::centred);
    g.setColour (theme::cyan);
    g.setFont (theme::display (72.0f, 0.0f));
    g.drawText (rank(), rankArea.withTrimmedTop (22.0f).withHeight (84.0f), juce::Justification::centred);
}

void MonarchEditor::paintSpectrum (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float step = r.getWidth() / (float) numBars;
    g.setGradientFill ({ theme::cyan, r.getX(), r.getY(), theme::purple, r.getX(), r.getBottom(), false });
    for (int i = 0; i < numBars; ++i)
    {
        const float idle = 0.06f + 0.04f * std::sin (phase * 2.0f + (float) i * 0.5f);
        const float h = r.getHeight() * juce::jmax (idle, bars[(size_t) i]);
        g.fillRoundedRectangle (r.getX() + (float) i * step, r.getBottom() - h, step - 3.0f, h, 1.5f);
    }
}

void MonarchEditor::paintRack (juce::Graphics& g)
{
    g.setColour (theme::border);
    g.fillRect (0, H - rackH, W, 1);
    for (auto& k : rack)
    {
        const auto knob = k.slider.getBounds().toFloat();
        const auto card = juce::Rectangle<float> (knob.getCentreX() - 102.0f, (float) (H - rackH) + 14.0f, 204.0f, (float) rackH - 34.0f);
        g.setColour (theme::panel);
        g.fillRoundedRectangle (card, 10.0f);
        g.setColour (theme::border);
        g.drawRoundedRectangle (card, 10.0f, 1.0f);
        g.setColour (theme::lilac);
        g.setFont (theme::display (13.0f));
        g.drawText (k.label, card.withHeight (34.0f), juce::Justification::centred);
        g.setColour (theme::muted);
        g.setFont (theme::body (14.0f));
        g.drawText (k.caption, card.withTop (knob.getBottom() + 2.0f), juce::Justification::centred);
    }
}
