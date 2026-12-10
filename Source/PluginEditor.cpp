#include "PluginEditor.h"

namespace
{
constexpr int W = 1200, H = 664, fps = 30;
constexpr float pi = juce::MathConstants<float>::pi;

// Layout (see DESIGN.md)
const juce::Rectangle<int> hud { 56, 74, 548, 244 }, spectrumArea { 74, 126, 356, 132 };
const juce::Rectangle<int> meterArea { 1050, 98, 94, 190 }, gapWindow { 922, 212, 108, 40 };
constexpr int moduleY = 334, moduleH = 306, miniY = moduleY + 232, miniH = 60;
struct Module { int x, w; const char* title; const char* kind; };
const Module modules[] = { { 56, 310, "TONE", "EQUALIZER" }, { 376, 240, "GLUE", "COMPRESSOR" }, { 626, 166, "AURA", "SATURATOR" },
                           { 802, 166, "WIDTH", "STEREO" }, { 978, 166, "LIMIT", "BRICKWALL" } };
const juce::Rectangle<int> toneCurve { 56 + 162, moduleY + 180, 134, 112 };
juce::Rectangle<int> mini (int module) { return { modules[module].x + 14, miniY, modules[module].w - 28, miniH }; }

juce::String format (const juce::String& id, double v)
{
    if (id == "trim" || id == "low" || id == "tilt" || id == "air" || id == "ceiling") return (v > 0.04 ? "+" : "") + juce::String (v, 1);
    if (id == "target") return juce::String (v, 1);
    if (id == "power")  return juce::String (juce::roundToInt (v));
    return juce::String (juce::roundToInt (v)) + "%";
}

void label (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> r, juce::Colour colour = theme::lilac,
            juce::Justification just = juce::Justification::centred)
{
    g.setColour (colour);
    g.setFont (theme::display (10.5f, 0.18f));
    g.drawText (text, r, just);
}
}

MonarchEditor::Knob& MonarchEditor::addKnob (const juce::String& id, const juce::String& text, juce::Rectangle<int> bounds, const juce::String& kind)
{
    auto* k = knobs.add (new Knob());
    k->id = id;
    k->label = text;
    auto& s = k->slider;
    s.setName (id);
    s.setTitle (text);
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (pi * 1.25f, pi * 2.75f, true);
    s.setWantsKeyboardFocus (true);
    s.getProperties().set ("kind", kind);
    s.getProperties().set ("bipolar", id == "trim" || id == "low" || id == "tilt" || id == "air");
    s.setBounds (bounds);
    addAndMakeVisible (s);
    auto* param = proc.apvts.getParameter (id);
    k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, s);
    s.textFromValueFunction = [id] (double v) { return format (id, v); }; // after the attachment, which installs its own
    s.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    return *k;
}

void MonarchEditor::addSelector (const juce::String& id, const juce::String& text, juce::Rectangle<int> bounds)
{
    auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id));
    jassert (choice != nullptr);
    auto* s = selectors.add (new Selector());
    s->label = text;
    s->control = std::make_unique<SegmentSelect> (*choice, choice->choices);
    s->control->setTitle (text);
    s->control->setBounds (bounds);
    addAndMakeVisible (*s->control);
}

MonarchEditor::MonarchEditor (MonarchProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    setSize (W, H);

    addKnob ("target", "TARGET", { 616, 166, 72, 72 });
    addKnob ("power", "POWER", { 704, 72, 212, 212 }, "encoder").slider.getProperties().set ("caption", "POWER");

    const int row1 = moduleY + 54, sel1 = moduleY + 194, sel2 = moduleY + 252;
    auto knob = [&] (const char* id, const char* text, int cx, int size) { addKnob (id, text, { cx - size / 2, row1 + (84 - size) / 2, size, size }); };
    auto select = [&] (const char* id, const char* text, int module, int y, int width = 0)
    {
        addSelector (id, text, { modules[module].x + 14, y, width > 0 ? width : modules[module].w - 28, 28 });
    };
    knob ("trim", "TRIM", 56 + 44, 68);   knob ("low", "LOW", 56 + 118, 68);
    knob ("tilt", "TILT", 56 + 192, 68);  knob ("air", "AIR", 56 + 266, 68);
    select ("lowcut", "LOW CUT  Hz", 0, sel1, 136);
    knob ("glue", "AMOUNT", 376 + 66, 84);   knob ("gluemix", "MIX", 376 + 174, 84);
    select ("attack", "ATTACK  ms", 1, sel1);  select ("release", "RELEASE  ms", 1, sel2);
    knob ("aura", "AMOUNT", 626 + 83, 84);   select ("auramode", "MODE", 2, sel1);
    knob ("width", "WIDTH", 802 + 83, 84);   select ("monobass", "MONO BASS  Hz", 3, sel1);
    knob ("ceiling", "CEILING", 978 + 83, 84); select ("limrelease", "RELEASE", 4, sel1);

    for (auto* b : { &arise, &bypass, &match, &slot, &prev, &next })
        addAndMakeVisible (*b);
    arise.getProperties().set ("lamp", true);
    arise.setBounds (922, 104, 108, 88);
    arise.onClick = [this] { startArise(); };
    bypass.setClickingTogglesState (true);
    bypass.setBounds (1040, 22, 104, 34);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "bypass", bypass);
    match.setClickingTogglesState (true);
    match.setBounds (930, 22, 100, 34);
    match.setTitle ("Level-match the bypassed signal");
    matchAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "match", match);
    slot.setBounds (836, 22, 84, 34);
    slot.setTitle ("Compare slot A or B");
    slot.onClick = [this] { toggleSlot(); };
    prev.setBounds (614, 98, 36, 34);
    next.setBounds (654, 98, 36, 34);
    prev.setTitle ("Previous preset");
    next.setTitle ("Next preset");
    prev.onClick = [this] { stepPreset (-1); };
    next.onClick = [this] { stepPreset (1); };

    renderPlate();
    startTimerHz (fps);
}

MonarchEditor::~MonarchEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MonarchEditor::stepPreset (int delta)
{
    const int n = proc.getNumPrograms();
    proc.setCurrentProgram ((proc.getCurrentProgram() + delta + n) % n);
    status = "PRESET LOADED: " + proc.getProgramName (proc.getCurrentProgram());
}

void MonarchEditor::toggleSlot()
{
    slots[activeSlot] = proc.apvts.copyState();
    activeSlot ^= 1;
    if (slots[activeSlot].isValid())
        proc.apvts.replaceState (slots[activeSlot].createCopy());
    slot.setButtonText (activeSlot == 0 ? "SLOT A" : "SLOT B");
    status = juce::String ("COMPARE SLOT ") + (activeSlot == 0 ? "A" : "B");
}

void MonarchEditor::startArise()
{
    if (proc.lufs.load() < -60.0f)
    {
        status = "NO SIGNAL. PLAY THE LOUDEST PART, THEN PRESS ARISE.";
        return;
    }
    ariseFrames = fps * 9 + 1;
    status = "LISTENING...";
}

// ---------------------------------------------------------------- static artwork

void MonarchEditor::renderPlate()
{
    plate = juce::Image (juce::Image::ARGB, W, H, true);
    juce::Graphics g (plate);

    g.setGradientFill ({ theme::ground, 0.0f, 0.0f, theme::groundLow, 0.0f, (float) H, false });
    g.fillAll();
    g.setGradientFill ({ theme::purple.withAlpha (0.20f), 810.0f, 178.0f, theme::purple.withAlpha (0.0f), 810.0f, 560.0f, true });
    g.fillAll();
    g.setGradientFill ({ theme::cyan.withAlpha (0.06f), 300.0f, 180.0f, theme::cyan.withAlpha (0.0f), 300.0f, 520.0f, true });
    g.fillAll();
    g.setColour (juce::Colours::white.withAlpha (0.045f)); // dot grid
    for (int y = 12; y < H; y += 24)
        for (int x = 12; x < W; x += 24)
            g.fillRect ((float) x, (float) y, 1.2f, 1.2f);

    // neon edges and corner brackets
    for (float y : { 0.0f, (float) H - 2.0f })
    {
        juce::ColourGradient edge (theme::cyan.withAlpha (0.0f), 0.0f, y, theme::cyan.withAlpha (0.0f), (float) W, y, false);
        edge.addColour (0.3, theme::cyan.withAlpha (0.9f));
        edge.addColour (0.7, theme::purple.withAlpha (0.9f));
        g.setGradientFill (edge);
        g.fillRect (0.0f, y, (float) W, 2.0f);
    }
    theme::drawBrackets (g, juce::Rectangle<float> (14.0f, 12.0f, (float) W - 28.0f, (float) H - 24.0f), 22.0f, theme::cyan.withAlpha (0.7f));

    // header
    g.setFont (theme::heavy (27.0f, 0.3f));
    for (float spread : { 3.0f, 1.5f })
    {
        g.setColour (theme::purple.withAlpha (0.35f));
        g.drawText ("MONARCH", juce::Rectangle<float> (56.0f - spread, 18.0f, 320.0f, 42.0f), juce::Justification::centredLeft);
        g.drawText ("MONARCH", juce::Rectangle<float> (56.0f + spread, 18.0f, 320.0f, 42.0f), juce::Justification::centredLeft);
    }
    g.setColour (juce::Colours::white);
    g.drawText ("MONARCH", 56, 18, 320, 42, juce::Justification::centredLeft);
    g.setColour (theme::muted);
    g.setFont (theme::body (14.0f).withExtraKerningFactor (0.22f));
    g.drawText ("MASTERING PROCESSOR", 300, 20, 260, 38, juce::Justification::centredLeft);
    label (g, "M-1", { 480, 20, 60, 38 }, theme::cyan, juce::Justification::centredLeft);
    g.setGradientFill ({ theme::purple.withAlpha (0.6f), 56.0f, 64.0f, theme::purple.withAlpha (0.0f), 1144.0f, 64.0f, false });
    g.fillRect (56.0f, 64.0f, 1088.0f, 1.0f);

    // HUD
    theme::drawGlass (g, hud.toFloat(), 18.0f);
    theme::drawBrackets (g, hud.toFloat().reduced (6.0f), 12.0f, theme::cyan.withAlpha (0.5f));

    label (g, "PRESET", { 606, 78, 92, 16 });
    label (g, "TARGET", { 606, 146, 92, 16 });
    label (g, "LUFS", { 606, 240, 92, 14 }, theme::muted);
    label (g, "AUTO MASTER", { 912, 82, 128, 16 });
    label (g, "TO TARGET", { 912, 256, 128, 14 }, theme::muted);
    theme::drawWindow (g, gapWindow.toFloat());
    label (g, "IN", { 1050, 78, 30, 16 });
    label (g, "GR", { 1082, 78, 30, 16 });
    label (g, "OUT", { 1114, 78, 30, 16 });

    // modules
    for (const auto& m : modules)
    {
        const juce::Rectangle<float> r ((float) m.x, (float) moduleY, (float) m.w, (float) moduleH);
        theme::drawGlass (g, r);
        g.setColour (theme::cyan);
        g.fillRect (r.getX() + 14.0f, r.getY() + 17.0f, 3.0f, 12.0f);
        g.setColour (juce::Colours::white);
        g.setFont (theme::display (14.0f, 0.22f));
        g.drawText (m.title, r.withTrimmedLeft (26.0f).withHeight (46.0f), juce::Justification::centredLeft);
        g.setColour (theme::muted);
        g.setFont (theme::body (11.5f).withExtraKerningFactor (0.08f));
        g.drawText (m.kind, r.withTrimmedRight (22.0f).withHeight (46.0f), juce::Justification::centredRight);
    }
    for (auto* k : knobs)
        if (k->id != "power" && k->id != "target")
            label (g, k->label, { k->slider.getBounds().getCentreX() - 50, moduleY + 54 + 88, 100, 14 });
    for (auto* s : selectors)
        label (g, s->label, s->control->getBounds().translated (0, -17).withHeight (14), theme::lilac, juce::Justification::centredLeft);

    theme::drawWindow (g, toneCurve.toFloat());
    for (int m : { 2, 3, 4 })
        theme::drawWindow (g, mini (m).toFloat());
}

// ---------------------------------------------------------------- animation

void MonarchEditor::tick()
{
    lnf.phase += 1.0f / (float) fps;
    auto smooth = [] (float& shown, float v, float up, float down) { shown += (v - shown) * (v > shown ? up : down); };
    auto level = [] (float gain) { return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (gain, -48.0f) + 48.0f) / 48.0f); };

    const float targets[5] = { level (proc.inPeak[0].load()), level (proc.inPeak[1].load()), juce::jlimit (0.0f, 1.0f, proc.reductionDb.load() / 12.0f),
                               level (proc.outPeak[0].load()), level (proc.outPeak[1].load()) };
    for (int i = 0; i < 5; ++i)
    {
        smooth (meter[i], targets[i], 0.7f, 0.12f);
        meterHold[i] = juce::jmax (meter[i], meterHold[i] - 0.006f);
    }
    smooth (shownLufs, proc.lufs.load(), 0.3f, 0.3f);
    smooth (shownPeak, proc.truePeakDb.load(), 0.7f, 0.08f);
    smooth (shownGr, proc.reductionDb.load(), 0.6f, 0.1f);
    smooth (shownCorr, proc.correlation.load(), 0.2f, 0.2f);
    smooth (energy, juce::jlimit (0.0f, 1.0f, (proc.outPeakDb.load() + 40.0f) / 40.0f), 0.5f, 0.08f);
    lnf.glow = juce::jlimit (0.0f, 1.0f, 0.25f + 0.25f * (0.5f + 0.5f * std::sin (lnf.phase * 2.0f * pi / 3.4f)) + 0.5f * energy);
    grHistory[(size_t) historyPos] = shownGr;
    historyPos = (historyPos + 1) % historySize;
    updateSpectrum();

    if (ariseFrames > 0)
    {
        // Every 1.5 s, once the loudness reading has caught up, move POWER by the remaining gap.
        --ariseFrames;
        auto* param = proc.apvts.getParameter ("power");
        const float lufs = proc.lufs.load(), target = value ("target");
        if (lufs > -60.0f && ariseFrames % (fps * 3 / 2) == 0 && ariseFrames > 0)
        {
            const float next = juce::jlimit (0.0f, 100.0f, value ("power") + (target - lufs) * 100.0f / MonarchProcessor::maxDriveDb);
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 (next));
            param->endChangeGesture();
        }
        if (ariseFrames == 0)
            status = std::abs (target - lufs) < 1.0f ? "MASTERED TO TARGET. EVERY CONTROL STAYS YOURS."
                                                     : "CLOSEST MATCH. LOWER TARGET OR RAISE TRIM.";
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
            const int lo = (int) (2.0f * std::pow (nyquistBins / 2.5f, (float) i / (float) numBars));
            const int hi = juce::jmax (lo + 1, (int) (2.0f * std::pow (nyquistBins / 2.5f, (float) (i + 1) / (float) numBars)));
            float peak = 0.0f;
            for (int b = lo; b < hi && b < (int) nyquistBins; ++b)
                peak = juce::jmax (peak, fftData[(size_t) b]);
            const float db = juce::Decibels::gainToDecibels (peak / nyquistBins, -72.0f) + 12.0f * (float) i / (float) numBars;
            bars[(size_t) i] = juce::jmax (juce::jlimit (0.0f, 1.0f, (db + 72.0f) / 66.0f), bars[(size_t) i]);
        }
    }
    for (size_t i = 0; i < bars.size(); ++i)
    {
        bars[i] *= 0.88f;
        barPeaks[i] = juce::jmax (bars[i], barPeaks[i] - 0.008f);
    }
}

juce::String MonarchEditor::rank() const
{
    if (shownLufs < -60.0f) return "-";
    const float off = std::abs (shownLufs - value ("target"));
    return off <= 0.75f ? "S" : off <= 2.0f ? "A" : off <= 3.5f ? "B" : off <= 5.5f ? "C" : off <= 8.0f ? "D" : "E";
}

// ---------------------------------------------------------------- live painting

void MonarchEditor::paint (juce::Graphics& g)
{
    g.drawImageAt (plate, 0, 0);
    paintHud (g);
    paintMeters (g);
    paintMiniDisplays (g);

    const bool silent = shownLufs < -60.0f;
    const float gap = value ("target") - shownLufs;
    g.setColour (silent ? theme::muted : std::abs (gap) < 1.0f ? theme::cyan : theme::amber);
    g.setFont (theme::mono (20.0f));
    g.drawText (silent ? "--.-" : (gap > 0.0f ? "+" : "") + juce::String (gap, 1), gapWindow, juce::Justification::centred);
}

void MonarchEditor::paintHud (juce::Graphics& g)
{
    const auto s = hud.reduced (14, 10);
    const bool bypassed = value ("bypass") > 0.5f;

    // title line
    g.setColour (theme::cyan);
    g.setFont (theme::mono (15.0f));
    g.drawText ("P" + juce::String (proc.getCurrentProgram() + 1).paddedLeft ('0', 2), s.getX() + 4, s.getY() + 4, 40, 26, juce::Justification::centredLeft);
    g.setColour (juce::Colours::white);
    g.setFont (theme::display (19.0f, 0.14f));
    g.drawText (proc.getProgramName (proc.getCurrentProgram()), s.getX() + 44, s.getY() + 4, 320, 26, juce::Justification::centredLeft);
    g.setFont (theme::mono (13.0f));
    g.setColour (bypassed ? theme::amber : theme::cyan);
    g.drawText (bypassed ? (value ("match") > 0.5f ? "BYPASS  MATCHED" : "BYPASS") : juce::String ("SLOT ") + (activeSlot == 0 ? "A" : "B"),
                s.getRight() - 170, s.getY() + 4, 150, 26, juce::Justification::centredRight);

    // spectrum: grid, glowing curve with a filled body, falling peak line
    const auto a = spectrumArea.toFloat();
    g.setColour (theme::purple.withAlpha (0.22f));
    for (int i = 0; i <= 4; ++i)
        g.fillRect (a.getX(), a.getY() + a.getHeight() * (float) i / 4.0f, a.getWidth(), 1.0f);
    const char* marks[] = { "50", "200", "1k", "5k", "15k" };
    const float at[] = { 0.07f, 0.31f, 0.56f, 0.81f, 0.97f };
    g.setFont (theme::mono (10.0f));
    for (int i = 0; i < 5; ++i)
    {
        g.setColour (theme::purple.withAlpha (0.22f));
        g.fillRect (a.getX() + a.getWidth() * at[i], a.getY(), 1.0f, a.getHeight());
        g.setColour (theme::muted);
        g.drawText (marks[i], juce::Rectangle<float> (a.getX() + a.getWidth() * at[i] - 20.0f, a.getBottom() + 2.0f, 40.0f, 12.0f), juce::Justification::centred);
    }
    auto trace = [&] (const std::array<float, numBars>& values, bool idle)
    {
        juce::Path p;
        for (int i = 0; i < numBars; ++i)
        {
            const float shimmer = idle ? 0.05f + 0.03f * std::sin (lnf.phase * 1.6f + (float) i * 0.4f) : 0.0f;
            const float x = a.getX() + a.getWidth() * (float) i / (float) (numBars - 1);
            const float y = a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, juce::jmax (shimmer, values[(size_t) i]));
            i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
        }
        return p.createPathWithRoundedCorners (6.0f);
    };
    const auto curve = trace (bars, true);
    auto body = curve;
    body.lineTo (a.getRight(), a.getBottom());
    body.lineTo (a.getX(), a.getBottom());
    body.closeSubPath();
    g.setGradientFill ({ theme::cyan.withAlpha (0.38f), a.getX(), a.getY(), theme::purple.withAlpha (0.04f), a.getX(), a.getBottom(), false });
    g.fillPath (body);
    theme::strokeGlow (g, curve, theme::cyan, 1.6f);
    g.setColour (theme::lilac.withAlpha (0.7f));
    g.strokePath (trace (barPeaks, false), juce::PathStrokeType (1.0f));

    // readings
    const int rx = s.getX() + 372, rw = s.getRight() - 4 - rx;
    const bool silent = shownLufs < -60.0f;
    g.setColour (theme::muted);
    g.setFont (theme::mono (11.0f));
    g.drawText ("LOUDNESS", rx, s.getY() + 40, rw, 12, juce::Justification::centredLeft);
    g.drawText ("LUFS", rx, s.getY() + 40, rw, 12, juce::Justification::centredRight);
    g.setColour (juce::Colours::white);
    g.setFont (theme::mono (40.0f));
    g.drawText (silent ? "--.-" : juce::String (shownLufs, 1), rx, s.getY() + 52, rw, 42, juce::Justification::centredRight);

    // loudness track from -24 to -4 with the target marked
    const juce::Rectangle<float> track ((float) rx, (float) s.getY() + 100.0f, (float) rw, 5.0f);
    auto toX = [&] (float lufs) { return track.getX() + track.getWidth() * juce::jlimit (0.0f, 1.0f, (lufs + 24.0f) / 20.0f); };
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillRoundedRectangle (track, 2.0f);
    if (! silent)
    {
        g.setGradientFill ({ theme::purple, track.getX(), 0.0f, theme::cyan, track.getRight(), 0.0f, false });
        g.fillRoundedRectangle (track.withRight (toX (shownLufs)), 2.0f);
    }
    g.setColour (juce::Colours::white);
    g.fillRect (toX (value ("target")) - 1.0f, track.getY() - 4.0f, 2.0f, 13.0f);

    auto row = [&] (int y, const juce::String& name, const juce::String& v, juce::Colour colour)
    {
        g.setColour (theme::muted);
        g.setFont (theme::mono (12.0f));
        g.drawText (name, rx, y, rw, 16, juce::Justification::centredLeft);
        g.setColour (colour);
        g.setFont (theme::mono (14.0f));
        g.drawText (v, rx, y, rw, 16, juce::Justification::centredRight);
    };
    row (s.getY() + 116, "TRUE PEAK dB", shownPeak < -60.0f ? "--.-" : juce::String (shownPeak, 1), shownPeak > -0.1f ? theme::red : theme::cyan);
    row (s.getY() + 134, "REDUCTION dB", juce::String (shownGr, 1), theme::cyan);

    // rank
    const juce::Rectangle<float> box ((float) rx, (float) s.getY() + 160.0f, (float) rw, 44.0f);
    g.setColour (theme::cyan.withAlpha (0.08f + 0.05f * std::sin (lnf.phase * 2.2f)));
    g.fillRoundedRectangle (box, 4.0f);
    theme::drawBrackets (g, box, 8.0f, theme::cyan);
    g.setColour (theme::muted);
    g.setFont (theme::mono (11.0f));
    g.drawText ("MIX RANK", box.reduced (12.0f, 0.0f), juce::Justification::centredLeft);
    g.setColour (theme::cyan);
    g.setFont (theme::heavy (30.0f, 0.0f));
    g.drawText (rank(), box.reduced (14.0f, 0.0f), juce::Justification::centredRight);

    // status line with a blinking cursor
    g.setColour (theme::cyan.withAlpha (0.9f));
    g.setFont (theme::mono (12.0f));
    g.drawText ("> " + status + (std::fmod (lnf.phase, 1.0f) < 0.5f ? "_" : ""), s.getX() + 4, s.getBottom() - 22, 366, 18, juce::Justification::centredLeft);

    // a scan line sweeping down the glass
    const float sweep = (float) hud.getY() + std::fmod (lnf.phase * 40.0f, (float) hud.getHeight());
    g.setGradientFill ({ theme::cyan.withAlpha (0.0f), 0.0f, sweep - 26.0f, theme::cyan.withAlpha (0.07f), 0.0f, sweep, false });
    g.fillRect ((float) hud.getX() + 1.0f, sweep - 26.0f, (float) hud.getWidth() - 20.0f, 26.0f);
}

void MonarchEditor::paintMeters (juce::Graphics& g)
{
    for (int m = 0; m < 5; ++m)
    {
        const juce::Rectangle<float> bar ((float) meterArea.getX() + (float) m * 21.0f, (float) meterArea.getY(), 10.0f, (float) meterArea.getHeight());
        const bool reduction = m == 2;
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRoundedRectangle (bar, 2.0f);
        if (meter[m] > 0.005f)
        {
            const float h = bar.getHeight() * meter[m];
            const auto fill = reduction ? bar.withHeight (h) : bar.withTop (bar.getBottom() - h);
            if (reduction)
                g.setColour (theme::amber);
            else
            {
                juce::ColourGradient grad (theme::purple, 0.0f, bar.getBottom(), theme::red, 0.0f, bar.getY(), false);
                grad.addColour (0.55, theme::cyan);
                grad.addColour (0.86, theme::amber);
                g.setGradientFill (grad);
            }
            g.fillRoundedRectangle (fill, 2.0f);
            g.setColour ((reduction ? theme::amber : theme::cyan).withAlpha (0.16f));
            g.fillRoundedRectangle (fill.expanded (3.0f, 0.0f), 3.0f);
        }
        const float holdY = reduction ? bar.getY() + bar.getHeight() * meterHold[m] : bar.getBottom() - bar.getHeight() * meterHold[m];
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.fillRect (bar.getX() - 1.0f, holdY - 1.0f, 12.0f, 1.5f);
    }
}

void MonarchEditor::paintMiniDisplays (juce::Graphics& g)
{
    auto tag = [&g] (const char* text, juce::Rectangle<float> r)
    {
        g.setColour (theme::muted);
        g.setFont (theme::mono (9.5f));
        g.drawText (text, r.reduced (6.0f, 3.0f), juce::Justification::topLeft);
    };

    { // TONE: the resulting EQ curve
        const auto r = toneCurve.toFloat().reduced (5.0f);
        g.setColour (theme::purple.withAlpha (0.25f));
        g.fillRect (r.getX(), r.getCentreY(), r.getWidth(), 1.0f);
        for (float f : { 100.0f, 1000.0f, 10000.0f })
            g.fillRect (r.getX() + r.getWidth() * std::log10 (f / 20.0f) / 3.0f, r.getY(), 1.0f, r.getHeight());
        const float low = value ("low"), tilt = value ("tilt"), air = value ("air");
        const int cut = (int) value ("lowcut");
        const float cutHz[] = { 0.0f, 20.0f, 30.0f, 40.0f };
        juce::Path curve;
        for (int i = 0; i <= 60; ++i)
        {
            const float f = 20.0f * std::pow (1000.0f, (float) i / 60.0f);
            float db = low / (1.0f + (f / 90.0f) * (f / 90.0f))
                     + tilt * 0.5f * (f * f - 650.0f * 650.0f) / (f * f + 650.0f * 650.0f)
                     + air * (f / 9000.0f) * (f / 9000.0f) / (1.0f + (f / 9000.0f) * (f / 9000.0f));
            if (cut > 0)
                db -= 10.0f * std::log10 (1.0f + std::pow (cutHz[cut] / f, 4.0f));
            const float x = r.getX() + r.getWidth() * (float) i / 60.0f;
            const float y = juce::jlimit (r.getY(), r.getBottom(), r.getCentreY() - db / 10.0f * r.getHeight() * 0.5f);
            i == 0 ? curve.startNewSubPath (x, y) : curve.lineTo (x, y);
        }
        theme::strokeGlow (g, curve, theme::cyan, 1.5f);
        tag ("RESPONSE", toneCurve.toFloat());
    }
    { // AURA: the saturation curve for the chosen mode and amount
        const auto r = mini (2).toFloat().reduced (5.0f);
        const float mix = value ("aura") * 0.01f;
        const int mode = (int) value ("auramode");
        constexpr float k = 2.5f;
        auto saturate = [=] (float x)
        {
            if (mode == 1) return x >= 0.0f ? std::tanh (k * x) / std::tanh (k) : std::tanh (k * 0.6f * x) / std::tanh (k * 0.6f);
            if (mode == 2) { const float v = juce::jlimit (-1.0f, 1.0f, x * 1.4f); return 1.5f * v - 0.5f * v * v * v; }
            return std::tanh (k * x) / std::tanh (k);
        };
        g.setColour (juce::Colours::white.withAlpha (0.14f));
        g.drawLine (r.getX(), r.getBottom(), r.getRight(), r.getY(), 1.0f);
        juce::Path curve;
        for (int i = 0; i <= 48; ++i)
        {
            const float x = -1.0f + 2.0f * (float) i / 48.0f;
            const float y = x + mix * (saturate (x) - x);
            const juce::Point<float> p (r.getX() + r.getWidth() * (float) i / 48.0f, r.getCentreY() - juce::jlimit (-1.0f, 1.0f, y) * r.getHeight() * 0.5f);
            i == 0 ? curve.startNewSubPath (p) : curve.lineTo (p);
        }
        theme::strokeGlow (g, curve, theme::lilac, 1.5f);
        tag ("CURVE", mini (2).toFloat());
    }
    { // WIDTH: stereo correlation, -1 (out of phase) to +1 (mono)
        const auto box = mini (3).toFloat();
        const auto track = juce::Rectangle<float> (box.getX() + 12.0f, box.getCentreY() + 6.0f, box.getWidth() - 24.0f, 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRoundedRectangle (track, 2.0f);
        const float x = track.getX() + track.getWidth() * (shownCorr + 1.0f) * 0.5f;
        g.setColour (shownCorr < 0.0f ? theme::red : theme::cyan);
        g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (x, track.getCentreX()), track.getY(), std::abs (x - track.getCentreX()), 4.0f), 2.0f);
        g.fillEllipse (x - 4.0f, track.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (theme::muted);
        g.setFont (theme::mono (9.5f));
        g.drawText ("-1", track.translated (0.0f, 8.0f).withHeight (12.0f), juce::Justification::centredLeft);
        g.drawText ("+1", track.translated (0.0f, 8.0f).withHeight (12.0f), juce::Justification::centredRight);
        tag ("PHASE", box);
    }
    { // LIMIT: gain-reduction history, newest on the right
        const auto r = mini (4).toFloat().reduced (5.0f);
        juce::Path area;
        area.startNewSubPath (r.getX(), r.getY());
        for (int i = 0; i < historySize; ++i)
        {
            const float v = juce::jlimit (0.0f, 1.0f, grHistory[(size_t) ((historyPos + i) % historySize)] / 12.0f);
            area.lineTo (r.getX() + r.getWidth() * (float) i / (float) (historySize - 1), r.getY() + v * r.getHeight());
        }
        area.lineTo (r.getRight(), r.getY());
        area.closeSubPath();
        g.setColour (theme::amber.withAlpha (0.35f));
        g.fillPath (area);
        g.setColour (theme::amber);
        g.strokePath (area, juce::PathStrokeType (1.0f));
        g.setColour (theme::muted);
        g.setFont (theme::mono (9.5f));
        g.drawText ("REDUCTION", mini (4).toFloat().reduced (6.0f, 3.0f), juce::Justification::bottomLeft);
    }
}
