#include "PluginEditor.h"

namespace
{
constexpr int W = 1200, H = 730, fps = 30;
constexpr float pi = juce::MathConstants<float>::pi;

// Layout (see DESIGN.md)
const juce::Rectangle<int> lcdBezel { 56, 74, 548, 244 }, lcdScreen { 68, 86, 524, 220 };
const juce::Rectangle<int> spectrumArea { 82, 132, 352, 128 }, toneCurve { 230, 546, 124, 128 };
const juce::Rectangle<int> meterArea { 1046, 96, 98, 190 }, powerReadout { 922, 206, 108, 34 };
constexpr int moduleY = 334, moduleH = 374;
struct Module { int x, w; const char* title; const char* kind; };
const Module modules[] = { { 56, 310, "TONE", "EQUALIZER" }, { 376, 240, "GLUE", "COMPRESSOR" }, { 626, 166, "AURA", "SATURATOR" },
                           { 802, 166, "WIDTH", "STEREO" }, { 978, 166, "LIMIT", "BRICKWALL" } };

juce::Point<float> polar (juce::Point<float> c, float radius, float angle)
{
    return { c.x + radius * std::sin (angle), c.y - radius * std::cos (angle) };
}

float switchSpan (int steps) { return steps >= 4 ? pi * 0.32f : pi * 0.26f; } // half-angle of the pointer travel

juce::String format (const juce::String& id, double v)
{
    if (id == "trim" || id == "low" || id == "tilt" || id == "air" || id == "ceiling") return (v > 0.04 ? "+" : "") + juce::String (v, 1);
    if (id == "target") return juce::String (v, 1);
    if (id == "power")  return juce::String (juce::roundToInt (v));
    return juce::String (juce::roundToInt (v)) + "%";
}
}

MonarchEditor::Control& MonarchEditor::add (const juce::String& id, const juce::String& label, juce::Rectangle<int> bounds, const juce::String& kind)
{
    auto* c = controls.add (new Control());
    c->id = id;
    c->label = label;
    auto& s = c->slider;
    s.setName (id);
    s.setTitle (label);
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setWantsKeyboardFocus (true);
    s.getProperties().set ("kind", kind);
    auto* param = proc.apvts.getParameter (id);

    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
    {
        c->positions = choice->choices;
        c->readout = false;
        const float span = switchSpan (choice->choices.size());
        s.getProperties().set ("steps", choice->choices.size());
        s.setRotaryParameters (2.0f * pi - span, 2.0f * pi + span, true);
        s.setMouseDragSensitivity (90);
    }
    else
    {
        s.setRotaryParameters (pi * 1.25f, pi * 2.75f, true);
        s.getProperties().set ("bipolar", id == "trim" || id == "low" || id == "tilt" || id == "air");
    }
    s.setBounds (bounds);
    addAndMakeVisible (s);
    c->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, s);
    if (c->positions.isEmpty()) // after the attachment, which installs its own text function
        s.textFromValueFunction = [id] (double v) { return format (id, v); };
    s.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    return *c;
}

MonarchEditor::MonarchEditor (MonarchProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    setSize (W, H);

    // top row
    add ("target", "TARGET", { 616, 168, 72, 72 });
    add ("power", "POWER", { 706, 76, 204, 204 }, "encoder").readout = false;

    // modules: row 1 knobs, row 2 switches
    const int row1 = moduleY + 62, row2 = moduleY + 232;
    auto knob = [&] (const char* id, const char* label, int cx, int size) { add (id, label, { cx - size / 2, row1, size, size }); };
    auto sw = [&] (const char* id, const char* label, int cx) { add (id, label, { cx - 42, row2, 84, 84 }, "switch"); };
    knob ("trim", "TRIM", 56 + 44, 66);   knob ("low", "LOW", 56 + 118, 66);
    knob ("tilt", "TILT", 56 + 192, 66);  knob ("air", "AIR", 56 + 266, 66);
    sw ("lowcut", "LOW CUT  Hz", 56 + 86);
    knob ("glue", "AMOUNT", 376 + 66, 84);   knob ("gluemix", "MIX", 376 + 174, 84);
    sw ("attack", "ATTACK  ms", 376 + 66);   sw ("release", "RELEASE  ms", 376 + 174);
    knob ("aura", "AMOUNT", 626 + 83, 84);   sw ("auramode", "MODE", 626 + 83);
    knob ("width", "WIDTH", 802 + 83, 84);   sw ("monobass", "MONO BASS  Hz", 802 + 83);
    knob ("ceiling", "CEILING", 978 + 83, 84); sw ("limrelease", "RELEASE", 978 + 83);

    for (auto* b : { &arise, &bypass, &slot, &prev, &next })
        addAndMakeVisible (*b);
    arise.getProperties().set ("lamp", true);
    arise.setBounds (922, 106, 108, 78);
    arise.onClick = [this] { startArise(); };
    bypass.setClickingTogglesState (true);
    bypass.setBounds (1032, 22, 112, 36);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "bypass", bypass);
    slot.setBounds (952, 22, 70, 36);
    slot.setTitle ("Compare slot A or B");
    slot.onClick = [this] { toggleSlot(); };
    prev.setBounds (614, 98, 36, 36);
    next.setBounds (654, 98, 36, 36);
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
    slot.setButtonText (activeSlot == 0 ? "A" : "B");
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
    juce::Random rnd (7);

    // faceplate with brushed grain
    g.setGradientFill ({ theme::plateTop, 0.0f, 0.0f, theme::plateBottom, 0.0f, (float) H, false });
    g.fillAll();
    for (int y = 0; y < H; ++y)
    {
        const float a = rnd.nextFloat();
        g.setColour (a > 0.5f ? juce::Colours::white.withAlpha ((a - 0.5f) * 0.07f) : juce::Colours::black.withAlpha ((0.5f - a) * 0.22f));
        g.fillRect (0, y, W, 1);
    }
    g.setGradientFill ({ theme::purple.withAlpha (0.10f), 600.0f, 0.0f, theme::purple.withAlpha (0.0f), 600.0f, 420.0f, true });
    g.fillAll();
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillRect (0, 0, W, 1);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRect (0, H - 2, W, 2);

    // rack ears
    for (int side = 0; side < 2; ++side)
    {
        const float x = side == 0 ? 0.0f : (float) W - 40.0f;
        g.setGradientFill ({ juce::Colour (0xff24222e), x, 0.0f, juce::Colour (0xff111017), x + 40.0f, 0.0f, false });
        g.fillRect (x, 0.0f, 40.0f, (float) H);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.fillRect (side == 0 ? 39.0f : x, 0.0f, 1.0f, (float) H);
        for (float y : { 64.0f, (float) H - 64.0f })
        {
            theme::drawRecess (g, { x + 9.0f, y - 15.0f, 22.0f, 30.0f }, 11.0f, juce::Colour (0xff040307));
            theme::drawScrew (g, x + 20.0f, y, 7.5f, 0.6f + y);
        }
        for (int i = 0; i < 9; ++i) // vent slots
            theme::drawRecess (g, { x + 12.0f, 300.0f + (float) i * 18.0f, 16.0f, 6.0f }, 3.0f, juce::Colour (0xff040307));
    }
    for (auto p : { juce::Point<float> (50.0f, 12.0f), { 1150.0f, 12.0f }, { 50.0f, (float) H - 12.0f }, { 1150.0f, (float) H - 12.0f } })
        theme::drawScrew (g, p.x, p.y, 4.5f, p.x * 0.01f);

    // header
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.setFont (theme::heavy (27.0f, 0.28f));
    g.drawText ("MONARCH", 64, 20, 300, 40, juce::Justification::centredLeft);
    g.setColour (theme::pale);
    g.drawText ("MONARCH", 63, 19, 300, 40, juce::Justification::centredLeft);
    g.setColour (theme::muted);
    g.setFont (theme::body (14.0f).withExtraKerningFactor (0.22f));
    g.drawText ("MASTERING PROCESSOR", 300, 21, 260, 38, juce::Justification::centredLeft);
    g.setColour (theme::lilac);
    g.setFont (theme::display (10.0f, 0.2f));
    g.drawText ("MODEL M-1", 480, 21, 120, 38, juce::Justification::centredLeft);
    g.setColour (theme::muted);
    g.drawText ("COMPARE", 868, 22, 80, 36, juce::Justification::centredRight);

    // LCD bezel and screen
    theme::drawRecess (g, lcdBezel.toFloat(), 10.0f, juce::Colour (0xff040308));
    g.setGradientFill ({ theme::lcdTop, 0.0f, (float) lcdScreen.getY(), theme::lcdBottom, 0.0f, (float) lcdScreen.getBottom(), false });
    g.fillRoundedRectangle (lcdScreen.toFloat(), 5.0f);
    g.setColour (theme::purple.withAlpha (0.25f));
    g.drawRoundedRectangle (lcdScreen.toFloat().reduced (0.5f), 5.0f, 1.0f);

    // labels around the top-row controls
    auto label = [&g] (const juce::String& text, juce::Rectangle<int> r, juce::Colour colour = theme::lilac)
    {
        g.setColour (colour);
        g.setFont (theme::display (10.5f, 0.18f));
        g.drawText (text, r, juce::Justification::centred);
    };
    label ("PRESET", { 606, 78, 92, 16 });
    label ("TARGET", { 606, 148, 92, 16 });
    label ("POWER", { 706, 286, 204, 16 });
    label ("AUTO MASTER", { 912, 84, 128, 16 });
    label ("POWER", { 912, 246, 128, 16 }, theme::muted);
    label ("IN", { 1046, 76, 34, 16 });
    label ("GR", { 1086, 76, 18, 16 });
    label ("OUT", { 1110, 76, 34, 16 });
    g.setFont (theme::mono (10.0f));
    g.setColour (theme::muted);
    const char* names[] = { "L", "R", "", "L", "R" };
    for (int i = 0; i < 5; ++i)
        g.drawText (names[i], meterArea.getX() + i * 21, meterArea.getBottom() + 4, 14, 12, juce::Justification::centred);
    theme::drawRecess (g, meterArea.toFloat().expanded (6.0f, 4.0f), 5.0f, juce::Colour (0xff040308));

    // modules
    for (const auto& m : modules)
    {
        const juce::Rectangle<float> r ((float) m.x, (float) moduleY, (float) m.w, (float) moduleH);
        theme::drawRecess (g, r, 9.0f, theme::recess);
        g.setColour (theme::purple.withAlpha (0.10f));
        g.fillRoundedRectangle (r.withHeight (40.0f), 9.0f);
        theme::drawLed (g, r.getX() + 20.0f, r.getY() + 21.0f, 3.5f, theme::purple, 1.0f);
        g.setColour (theme::pale);
        g.setFont (theme::display (14.0f, 0.22f));
        g.drawText (m.title, r.withTrimmedLeft (34.0f).withHeight (42.0f), juce::Justification::centredLeft);
        g.setColour (theme::muted);
        g.setFont (theme::body (11.5f).withExtraKerningFactor (0.08f));
        g.drawText (m.kind, r.withTrimmedRight (14.0f).withHeight (42.0f), juce::Justification::centredRight);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillRect (r.getX() + 12.0f, r.getY() + 212.0f, r.getWidth() - 24.0f, 1.0f);
    }

    // per-control artwork: labels, tick marks, switch position legends, readout windows
    for (auto* c : controls)
    {
        const auto b = c->slider.getBounds().toFloat();
        const auto centre = b.getCentre();
        if (c->id == "power" || c->id == "target")
        {
            if (c->id == "target")
                theme::drawRecess (g, { centre.x - 32.0f, b.getBottom() + 4.0f, 64.0f, 22.0f }, 4.0f, theme::lcdTop);
            continue;
        }
        if (c->positions.isEmpty())
        {
            for (int i = 0; i <= 10; ++i) // scale ticks outside the LED ring
            {
                const float a = pi * 1.25f + pi * 1.5f * (float) i / 10.0f;
                g.setColour (juce::Colours::white.withAlpha (i % 5 == 0 ? 0.45f : 0.2f));
                g.drawLine ({ polar (centre, b.getWidth() * 0.5f + 1.0f, a), polar (centre, b.getWidth() * 0.5f + (i % 5 == 0 ? 6.0f : 4.0f), a) }, 1.0f);
            }
            g.setColour (theme::lilac);
            g.setFont (theme::display (10.5f, 0.18f));
            g.drawText (c->label, juce::Rectangle<float> (centre.x - 60.0f, b.getBottom() + 8.0f, 120.0f, 14.0f), juce::Justification::centred);
            theme::drawRecess (g, { centre.x - 32.0f, b.getBottom() + 28.0f, 64.0f, 22.0f }, 4.0f, theme::lcdTop);
        }
        else
        {
            const int n = c->positions.size();
            const float span = switchSpan (n);
            g.setFont (theme::mono (12.0f));
            g.setColour (theme::text);
            for (int i = 0; i < n; ++i)
            {
                const auto p = polar (centre, 51.0f, -span + 2.0f * span * (float) i / (float) (n - 1));
                g.drawText (c->positions[i], juce::Rectangle<float> (p.x - 24.0f, p.y - 9.0f, 48.0f, 14.0f), juce::Justification::centred);
            }
            g.setColour (theme::lilac);
            g.setFont (theme::display (10.5f, 0.18f));
            g.drawText (c->label, juce::Rectangle<float> (centre.x - 70.0f, b.getBottom() + 2.0f, 140.0f, 14.0f), juce::Justification::centred);
        }
    }

    theme::drawRecess (g, toneCurve.toFloat(), 5.0f, theme::lcdTop);
    g.setColour (theme::lilac);
    g.setFont (theme::display (10.5f, 0.18f));
    g.drawText ("RESPONSE", toneCurve.getX(), toneCurve.getBottom() + 4, toneCurve.getWidth(), 14, juce::Justification::centred);
    theme::drawRecess (g, powerReadout.toFloat(), 5.0f, theme::lcdTop);
}

// ---------------------------------------------------------------- animation

void MonarchEditor::tick()
{
    phase += 1.0f / (float) fps;
    auto smooth = [] (float& shown, float v, float up, float down) { shown += (v - shown) * (v > shown ? up : down); };
    auto level = [] (float gain) { return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (gain, -48.0f) + 48.0f) / 48.0f); };

    smooth (meter[0], level (proc.inPeak[0].load()), 0.7f, 0.12f);
    smooth (meter[1], level (proc.inPeak[1].load()), 0.7f, 0.12f);
    smooth (meter[2], juce::jlimit (0.0f, 1.0f, proc.reductionDb.load() / 12.0f), 0.7f, 0.12f);
    smooth (meter[3], level (proc.outPeak[0].load()), 0.7f, 0.12f);
    smooth (meter[4], level (proc.outPeak[1].load()), 0.7f, 0.12f);
    smooth (shownLufs, proc.lufs.load(), 0.3f, 0.3f);
    smooth (shownPeak, proc.outPeakDb.load(), 0.7f, 0.08f);
    smooth (shownGr, proc.reductionDb.load(), 0.6f, 0.1f);
    smooth (energy, juce::jlimit (0.0f, 1.0f, (proc.outPeakDb.load() + 40.0f) / 40.0f), 0.5f, 0.08f);
    lnf.glow = juce::jlimit (0.0f, 1.0f, 0.25f + 0.25f * (0.5f + 0.5f * std::sin (phase * 2.0f * pi / 3.4f)) + 0.5f * energy);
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
        barPeaks[i] = juce::jmax (bars[i], barPeaks[i] - 0.012f);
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
    paintLcd (g);
    paintMeters (g);
    paintReadouts (g);
    paintToneCurve (g);
}

void MonarchEditor::paintLcd (juce::Graphics& g)
{
    const auto s = lcdScreen;
    const bool bypassed = value ("bypass") > 0.5f;

    // title line
    g.setColour (theme::cyan);
    g.setFont (theme::mono (15.0f));
    g.drawText ("P" + juce::String (proc.getCurrentProgram() + 1).paddedLeft ('0', 2), s.getX() + 14, s.getY() + 10, 40, 24, juce::Justification::centredLeft);
    g.setColour (theme::pale);
    g.setFont (theme::display (19.0f, 0.14f));
    g.drawText (proc.getProgramName (proc.getCurrentProgram()), s.getX() + 54, s.getY() + 10, 300, 24, juce::Justification::centredLeft);
    g.setFont (theme::mono (13.0f));
    g.setColour (bypassed ? theme::amber : theme::cyan);
    g.drawText (bypassed ? "BYPASS" : juce::String ("SLOT ") + (activeSlot == 0 ? "A" : "B"), s.getRight() - 150, s.getY() + 10, 136, 24, juce::Justification::centredRight);
    g.setColour (theme::purple.withAlpha (0.4f));
    g.fillRect (s.getX() + 14, s.getY() + 40, s.getWidth() - 28, 1);

    // segmented spectrum with falling peak markers
    const auto a = spectrumArea.toFloat();
    const float bw = a.getWidth() / (float) numBars, sh = a.getHeight() / (float) numSegments;
    for (int i = 0; i < numBars; ++i)
    {
        const float idle = 0.08f + 0.05f * std::sin (phase * 1.6f + (float) i * 0.45f);
        const int lit = juce::roundToInt (juce::jmax (idle, bars[(size_t) i]) * (float) numSegments);
        const int peakSeg = juce::roundToInt (barPeaks[(size_t) i] * (float) numSegments);
        for (int sgm = 0; sgm < numSegments; ++sgm)
        {
            const juce::Rectangle<float> cell (a.getX() + (float) i * bw, a.getBottom() - (float) (sgm + 1) * sh, bw - 2.0f, sh - 2.0f);
            const float f = (float) sgm / (float) (numSegments - 1);
            if (sgm < lit)             g.setColour (theme::purple.interpolatedWith (theme::cyan, f));
            else if (sgm == peakSeg && peakSeg > 1) g.setColour (theme::pale.withAlpha (0.45f));
            else                       g.setColour (theme::purple.withAlpha (0.10f));
            g.fillRect (cell);
        }
    }
    g.setColour (theme::muted);
    g.setFont (theme::mono (10.0f));
    const char* marks[] = { "50", "200", "1k", "5k", "15k" };
    const float at[] = { 0.07f, 0.31f, 0.56f, 0.81f, 0.97f };
    for (int i = 0; i < 5; ++i)
        g.drawText (marks[i], juce::Rectangle<float> (a.getX() + a.getWidth() * at[i] - 20.0f, a.getBottom() + 1.0f, 40.0f, 12.0f), juce::Justification::centred);

    // readings
    const int rx = s.getX() + 384, rw = s.getRight() - 14 - rx;
    const bool silent = shownLufs < -60.0f;
    g.setColour (theme::muted);
    g.setFont (theme::mono (11.0f));
    g.drawText ("LOUDNESS", rx, s.getY() + 48, rw, 12, juce::Justification::centredLeft);
    g.drawText ("LUFS", rx, s.getY() + 48, rw, 12, juce::Justification::centredRight);
    g.setColour (theme::pale);
    g.setFont (theme::mono (40.0f));
    g.drawText (silent ? "--.-" : juce::String (shownLufs, 1), rx, s.getY() + 60, rw, 42, juce::Justification::centredRight);
    auto row = [&] (int y, const juce::String& name, const juce::String& v)
    {
        g.setColour (theme::muted);
        g.setFont (theme::mono (12.0f));
        g.drawText (name, rx, y, rw, 16, juce::Justification::centredLeft);
        g.setColour (theme::cyan);
        g.setFont (theme::mono (14.0f));
        g.drawText (v, rx, y, rw, 16, juce::Justification::centredRight);
    };
    row (s.getY() + 106, "TARGET", juce::String (value ("target"), 1));
    row (s.getY() + 124, "PEAK dB", shownPeak < -60.0f ? "--.-" : juce::String (shownPeak, 1));
    row (s.getY() + 142, "REDUCE dB", juce::String (shownGr, 1));

    // rank box
    const juce::Rectangle<float> box ((float) rx, (float) s.getY() + 166.0f, (float) rw, 42.0f);
    g.setColour (theme::cyan.withAlpha (0.10f + 0.05f * std::sin (phase * 2.2f)));
    g.fillRoundedRectangle (box, 4.0f);
    g.setColour (theme::cyan.withAlpha (0.6f));
    g.drawRoundedRectangle (box.reduced (0.5f), 4.0f, 1.0f);
    g.setColour (theme::muted);
    g.setFont (theme::mono (11.0f));
    g.drawText ("MIX RANK", box.reduced (10.0f, 0.0f), juce::Justification::centredLeft);
    g.setColour (theme::cyan);
    g.setFont (theme::heavy (30.0f, 0.0f));
    g.drawText (rank(), box.reduced (12.0f, 0.0f), juce::Justification::centredRight);

    // status line with a blinking cursor
    g.setColour (theme::cyan.withAlpha (0.9f));
    g.setFont (theme::mono (12.0f));
    g.drawText ("> " + status + (std::fmod (phase, 1.0f) < 0.5f ? "_" : ""), s.getX() + 14, s.getBottom() - 26, 366, 18, juce::Justification::centredLeft);

    // glass: scanlines and a soft reflection
    g.setColour (juce::Colours::black.withAlpha (0.16f));
    for (int y = s.getY(); y < s.getBottom(); y += 3)
        g.fillRect (s.getX(), y, s.getWidth(), 1);
    g.setGradientFill ({ juce::Colours::white.withAlpha (0.06f), (float) s.getX(), (float) s.getY(), juce::Colours::transparentWhite, (float) s.getX() + 200.0f, (float) s.getY() + 130.0f, false });
    g.fillRoundedRectangle (s.toFloat(), 5.0f);
}

void MonarchEditor::paintMeters (juce::Graphics& g)
{
    constexpr int segments = 24;
    const float sh = (float) meterArea.getHeight() / (float) segments;
    for (int m = 0; m < 5; ++m)
    {
        const float x = (float) meterArea.getX() + (float) m * 21.0f;
        const bool reduction = m == 2;
        const int lit = juce::roundToInt (meter[m] * (float) segments);
        for (int sgm = 0; sgm < segments; ++sgm)
        {
            // reduction reads downward from the top, levels upward from the bottom
            const float y = reduction ? (float) meterArea.getY() + (float) sgm * sh : (float) meterArea.getBottom() - (float) (sgm + 1) * sh;
            const float f = (float) sgm / (float) (segments - 1);
            const auto colour = reduction ? theme::amber : f > 0.92f ? theme::red : f > 0.78f ? theme::amber : theme::purple.interpolatedWith (theme::cyan, f / 0.78f);
            g.setColour (sgm < lit ? colour : colour.withAlpha (0.10f));
            g.fillRoundedRectangle (x, y + 1.0f, 14.0f, sh - 2.0f, 1.0f);
        }
    }
}

void MonarchEditor::paintReadouts (juce::Graphics& g)
{
    g.setFont (theme::mono (14.0f));
    for (auto* c : controls)
    {
        if (! c->readout && c->id != "power")
            continue;
        const auto b = c->slider.getBounds().toFloat();
        const bool top = c->id == "target";
        const auto r = c->id == "power" ? powerReadout.toFloat()
                                        : juce::Rectangle<float> (b.getCentreX() - 32.0f, b.getBottom() + (top ? 4.0f : 28.0f), 64.0f, 22.0f);
        g.setColour (c->slider.isMouseOverOrDragging() ? theme::pale : theme::cyan);
        if (c->id == "power")
            g.setFont (theme::mono (22.0f));
        g.drawText (c->slider.getTextFromValue (c->slider.getValue()), r, juce::Justification::centred);
        g.setFont (theme::mono (14.0f));
    }
}

void MonarchEditor::paintToneCurve (juce::Graphics& g)
{
    const auto r = toneCurve.toFloat().reduced (6.0f);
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
    g.setColour (theme::cyan.withAlpha (0.3f));
    g.strokePath (curve, juce::PathStrokeType (4.0f));
    g.setColour (theme::cyan);
    g.strokePath (curve, juce::PathStrokeType (1.6f));
}
