#include "OracleEditor.h"

namespace
{
constexpr int W = 1200, H = 664;
const juce::Rectangle<int> specBox { 56, 74, 640, 296 }, specArea { 76, 116, 600, 220 }, scopeBox { 706, 74, 296, 296 },
                           loudBox { 1012, 74, 132, 296 }, readBox { 56, 384, 300, 256 }, checkBox { 366, 384, 440, 256 },
                           balanceBox { 816, 384, 170, 256 }, setupBox { 996, 384, 148, 256 };

juce::String lufs (float v) { return v < -70.0f ? juce::String ("--.-") : juce::String (v, 1); }
}

OracleEditor::OracleEditor (OracleProcessor& p) : ConsoleEditor (p, p.apvts, W, H), proc (p)
{
    addSelector ("profile", "TARGET LUFS", { setupBox.getX() + 14, setupBox.getY() + 70, setupBox.getWidth() - 28, 28 });
    addSelector ("speed", "SPEED", { setupBox.getX() + 14, setupBox.getY() + 128, setupBox.getWidth() - 28, 28 });
    addToggle ("freeze", "FREEZE", { setupBox.getX() + 14, setupBox.getY() + 172, setupBox.getWidth() - 28, 32 });
    resetButton.setBounds (setupBox.getX() + 14, setupBox.getY() + 210, setupBox.getWidth() - 28, 32);
    resetButton.setTitle ("Reset the long-term readings");
    resetButton.onClick = [this] { proc.requestReset(); };
    addAndMakeVisible (resetButton);

    juce::Graphics g (plate);
    drawBackdrop (g, "ORACLE", "SOUND VISUALIZER", "O-1", theme::cyan, { 380.0f, 200.0f });
    label (g, "AUDIO PASSES THROUGH UNCHANGED", { 800, 20, 344, 38 }, theme::muted, juce::Justification::centredRight);
    drawModule (g, specBox, "SPECTRUM", "20 Hz TO 20 kHz");
    drawModule (g, scopeBox, "STEREO FIELD");
    drawModule (g, loudBox, "LUFS");
    drawModule (g, readBox, "READINGS");
    drawModule (g, checkBox, "CHECKS");
    drawModule (g, balanceBox, "BALANCE");
    drawModule (g, setupBox, "SETUP");
    drawControlLabels (g);
}

void OracleEditor::advance()
{
    if (value ("freeze") > 0.5f)
        return;
    shown = proc.getReadings();
    const int speed = (int) value ("speed");
    const float fall = speed == 0 ? 0.95f : speed == 1 ? 0.88f : 0.72f;

    if (proc.pullSpectrumBlock (fftData.data()))
    {
        std::fill (fftData.begin() + OracleProcessor::fftSize, fftData.end(), 0.0f);
        window.multiplyWithWindowingTable (fftData.data(), (size_t) OracleProcessor::fftSize);
        fft.performFrequencyOnlyForwardTransform (fftData.data());
        const float bins = (float) OracleProcessor::fftSize * 0.5f;
        const float hzPerBin = (float) proc.getSampleRate() / (float) OracleProcessor::fftSize;
        for (int i = 0; i < numBars; ++i)
        {
            const float f0 = 20.0f * std::pow (1000.0f, (float) i / (float) numBars), f1 = 20.0f * std::pow (1000.0f, (float) (i + 1) / (float) numBars);
            const int lo = juce::jmax (1, (int) (f0 / juce::jmax (1.0f, hzPerBin))), hi = juce::jmax (lo + 1, (int) (f1 / juce::jmax (1.0f, hzPerBin)));
            float peak = 0.0f;
            for (int b = lo; b < hi && b < (int) bins; ++b)
                peak = juce::jmax (peak, fftData[(size_t) b]);
            const float level = juce::Decibels::gainToDecibels (peak / bins, -90.0f) + 9.0f * (float) i / (float) numBars; // gentle tilt so a balanced mix reads flat
            bars[(size_t) i] = juce::jmax (juce::jlimit (0.0f, 1.0f, (level + 84.0f) / 84.0f), bars[(size_t) i]);
        }
    }
    for (size_t i = 0; i < bars.size(); ++i)
    {
        bars[i] *= fall;
        peaks[i] = juce::jmax (bars[i], peaks[i] - 0.004f);
    }
    proc.pullScopeBlock (scopeL.data(), scopeR.data());
    lnf.glow = 0.5f;
}

void OracleEditor::paint (juce::Graphics& g)
{
    g.drawImageAt (plate, 0, 0);
    paintSpectrum (g);
    paintScope (g);
    paintLoudness (g);
    paintReadings (g);
    paintChecks (g);
    paintBalance (g);
}

void OracleEditor::paintSpectrum (juce::Graphics& g)
{
    const auto a = specArea.toFloat();
    g.setFont (theme::mono (10.0f));
    for (auto [f, text] : { std::pair { 50.0f, "50" }, { 100.0f, "100" }, { 200.0f, "200" }, { 500.0f, "500" }, { 1000.0f, "1k" },
                            { 2000.0f, "2k" }, { 5000.0f, "5k" }, { 10000.0f, "10k" } })
    {
        const float x = a.getX() + a.getWidth() * std::log10 (f / 20.0f) / 3.0f;
        g.setColour (theme::purple.withAlpha (0.22f));
        g.fillRect (x, a.getY(), 1.0f, a.getHeight());
        g.setColour (theme::muted);
        g.drawText (text, juce::Rectangle<float> (x - 20.0f, a.getBottom() + 3.0f, 40.0f, 12.0f), juce::Justification::centred);
    }
    for (int i = 0; i <= 4; ++i)
    {
        g.setColour (theme::purple.withAlpha (0.22f));
        g.fillRect (a.getX(), a.getY() + a.getHeight() * (float) i / 4.0f, a.getWidth(), 1.0f);
    }
    auto trace = [&] (const std::array<float, numBars>& v, bool idle)
    {
        juce::Path p;
        for (int i = 0; i < numBars; ++i)
        {
            const float shimmer = idle ? 0.03f + 0.015f * std::sin (lnf.phase * 1.6f + (float) i * 0.3f) : 0.0f;
            const juce::Point<float> pt (a.getX() + a.getWidth() * (float) i / (float) (numBars - 1),
                                         a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, juce::jmax (shimmer, v[(size_t) i])));
            i == 0 ? p.startNewSubPath (pt) : p.lineTo (pt);
        }
        return p.createPathWithRoundedCorners (5.0f);
    };
    const auto curve = trace (bars, true);
    auto body = curve;
    body.lineTo (a.getRight(), a.getBottom());
    body.lineTo (a.getX(), a.getBottom());
    body.closeSubPath();
    juce::ColourGradient fill (theme::purple.withAlpha (0.45f), a.getX(), 0.0f, theme::cyan.withAlpha (0.45f), a.getRight(), 0.0f, false);
    g.setGradientFill (fill);
    g.setOpacity (0.55f);
    g.fillPath (body);
    g.setOpacity (1.0f);
    theme::strokeGlow (g, curve, theme::cyan, 1.6f);
    g.setColour (theme::lilac.withAlpha (0.7f));
    g.strokePath (trace (peaks, false), juce::PathStrokeType (1.0f));
}

void OracleEditor::paintScope (juce::Graphics& g)
{
    const auto box = scopeBox.toFloat().withTrimmedTop (44.0f).reduced (18.0f, 10.0f);
    const auto c = box.getCentre();
    const float radius = juce::jmin (box.getWidth(), box.getHeight()) * 0.5f;
    g.setColour (theme::purple.withAlpha (0.3f));
    g.drawEllipse (c.x - radius, c.y - radius, radius * 2.0f, radius * 2.0f, 1.0f);
    g.drawEllipse (c.x - radius * 0.5f, c.y - radius * 0.5f, radius, radius, 1.0f);
    g.drawLine (c.x, c.y - radius, c.x, c.y + radius, 1.0f);            // mono axis
    g.drawLine (c.x - radius, c.y, c.x + radius, c.y, 1.0f);            // side axis
    const float d = radius * 0.7071f;
    g.setColour (theme::purple.withAlpha (0.18f));
    g.drawLine (c.x - d, c.y - d, c.x + d, c.y + d, 1.0f);              // left channel
    g.drawLine (c.x + d, c.y - d, c.x - d, c.y + d, 1.0f);              // right channel
    g.setColour (theme::muted);
    g.setFont (theme::mono (10.0f));
    g.drawText ("L", juce::Rectangle<float> (c.x - d - 16.0f, c.y - d - 14.0f, 14.0f, 12.0f), juce::Justification::centred);
    g.drawText ("R", juce::Rectangle<float> (c.x + d + 2.0f, c.y - d - 14.0f, 14.0f, 12.0f), juce::Justification::centred);
    g.drawText ("MONO", juce::Rectangle<float> (c.x - 20.0f, c.y - radius - 13.0f, 40.0f, 12.0f), juce::Justification::centred);

    // each sample is a dot: up = both speakers together, sideways = the difference between them
    g.setColour (theme::cyan.withAlpha (0.55f));
    for (int i = 0; i < OracleProcessor::scopeSize; ++i)
    {
        const float l = scopeL[(size_t) i], r = scopeR[(size_t) i];
        const float x = juce::jlimit (-1.0f, 1.0f, (r - l) * 0.7071f), y = juce::jlimit (-1.0f, 1.0f, (l + r) * 0.7071f);
        g.fillRect (c.x + x * radius - 0.8f, c.y - y * radius - 0.8f, 1.6f, 1.6f);
    }
}

void OracleEditor::paintLoudness (juce::Graphics& g)
{
    const auto box = loudBox.toFloat().withTrimmedTop (48.0f).reduced (14.0f, 0.0f).withTrimmedBottom (40.0f);
    const float values[3] = { shown.momentary, shown.shortTerm, shown.integrated };
    const char* names[3] = { "M", "S", "I" };
    auto yFor = [&box] (float v) { return box.getBottom() - box.getHeight() * juce::jlimit (0.0f, 1.0f, (v + 40.0f) / 40.0f); };
    for (int i = 0; i < 3; ++i)
    {
        const juce::Rectangle<float> bar (box.getX() + 6.0f + (float) i * 34.0f, box.getY(), 20.0f, box.getHeight());
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRoundedRectangle (bar, 3.0f);
        if (values[i] > -40.0f)
        {
            g.setGradientFill ({ theme::cyan, 0.0f, bar.getY(), theme::purple, 0.0f, bar.getBottom(), false });
            g.fillRoundedRectangle (bar.withTop (yFor (values[i])), 3.0f);
        }
        g.setColour (i == 2 ? juce::Colours::white : theme::muted);
        g.setFont (theme::display (11.0f, 0.1f));
        g.drawText (names[i], bar.withY (bar.getBottom() + 4.0f).withHeight (14.0f), juce::Justification::centred);
        g.setFont (theme::mono (10.5f));
        g.setColour (theme::cyan);
        g.drawText (lufs (values[i]), bar.expanded (8.0f, 0.0f).withY (bar.getBottom() + 19.0f).withHeight (13.0f), juce::Justification::centred);
    }
    const float ty = yFor (proc.getTarget());
    g.setColour (juce::Colours::white);
    g.fillRect (box.getX(), ty - 1.0f, box.getWidth(), 2.0f);
    g.setFont (theme::mono (9.5f));
    g.drawText ("TARGET", juce::Rectangle<float> (box.getX(), ty - 13.0f, box.getWidth(), 11.0f), juce::Justification::centredRight);
}

void OracleEditor::paintReadings (juce::Graphics& g)
{
    const auto box = readBox.reduced (18, 0);
    g.setColour (theme::muted);
    g.setFont (theme::mono (11.0f));
    g.drawText ("INTEGRATED LOUDNESS", box.getX(), readBox.getY() + 48, box.getWidth(), 12, juce::Justification::centredLeft);
    g.drawText ("LUFS", box.getX(), readBox.getY() + 48, box.getWidth(), 12, juce::Justification::centredRight);
    g.setColour (juce::Colours::white);
    g.setFont (theme::mono (46.0f));
    g.drawText (lufs (shown.integrated), box.getX(), readBox.getY() + 60, box.getWidth(), 48, juce::Justification::centredRight);

    int y = readBox.getY() + 118;
    auto row = [&] (const juce::String& name, const juce::String& v, juce::Colour colour = theme::cyan)
    {
        g.setColour (theme::muted);
        g.setFont (theme::mono (12.0f));
        g.drawText (name, box.getX(), y, box.getWidth(), 18, juce::Justification::centredLeft);
        g.setColour (colour);
        g.setFont (theme::mono (15.0f));
        g.drawText (v, box.getX(), y, box.getWidth(), 18, juce::Justification::centredRight);
        y += 24;
    };
    const bool silent = shown.integrated < -70.0f;
    row ("SHORT-TERM (3 s)", lufs (shown.shortTerm));
    row ("MOMENTARY (0.4 s)", lufs (shown.momentary));
    row ("TRUE PEAK MAX dB", shown.truePeakMax < -90.0f ? "--.-" : juce::String (shown.truePeakMax, 1), shown.truePeakMax > -1.0f ? theme::red : theme::cyan);
    row ("PEAK TO LOUDNESS dB", silent ? "--.-" : juce::String (shown.truePeakMax - shown.integrated, 1));
    row ("PHASE", juce::String (shown.correlation, 2), shown.correlation < 0.0f ? theme::red : theme::cyan);
}

void OracleEditor::paintChecks (juce::Graphics& g)
{
    const auto checks = oracle::evaluate (shown, proc.getTarget());
    int warnings = 0, waiting = 0;
    for (const auto& c : checks)
    {
        warnings += c.state == oracle::State::warn ? 1 : 0;
        waiting += c.state == oracle::State::waiting ? 1 : 0;
    }
    const auto verdictColour = waiting > 0 ? theme::muted : warnings == 0 ? theme::cyan : theme::amber;
    g.setColour (verdictColour);
    g.setFont (theme::display (13.0f, 0.18f));
    g.drawText (waiting > 0 ? "LISTENING" : warnings == 0 ? "ALL CLEAR" : juce::String (warnings) + " TO FIX",
                checkBox.withTrimmedRight (22).withHeight (44), juce::Justification::centredRight);

    int y = checkBox.getY() + 50;
    for (const auto& c : checks)
    {
        const auto colour = c.state == oracle::State::ok ? theme::cyan : c.state == oracle::State::warn ? theme::amber : theme::muted;
        const float cx = (float) checkBox.getX() + 26.0f, cy = (float) y + 11.0f;
        // shape as well as colour: a filled dot is fine, a diamond needs attention, a ring is still waiting
        if (c.state == oracle::State::warn)
        {
            juce::Path diamond;
            diamond.addQuadrilateral (cx, cy - 6.0f, cx + 6.0f, cy, cx, cy + 6.0f, cx - 6.0f, cy);
            g.setColour (colour);
            g.fillPath (diamond);
        }
        else
        {
            g.setColour (colour);
            if (c.state == oracle::State::ok) g.fillEllipse (cx - 4.5f, cy - 4.5f, 9.0f, 9.0f);
            else                              g.drawEllipse (cx - 4.5f, cy - 4.5f, 9.0f, 9.0f, 1.2f);
        }
        g.setColour (theme::text);
        g.setFont (theme::display (10.5f, 0.14f));
        g.drawText (c.name, checkBox.getX() + 44, y, 150, 22, juce::Justification::centredLeft);
        g.setColour (colour);
        g.setFont (theme::mono (12.5f));
        g.drawText (c.message, checkBox.getX() + 190, y, checkBox.getWidth() - 208, 22, juce::Justification::centredLeft);
        y += 25;
    }
}

void OracleEditor::paintBalance (juce::Graphics& g)
{
    const auto box = balanceBox.toFloat().withTrimmedTop (50.0f).reduced (16.0f, 0.0f).withTrimmedBottom (26.0f);
    const float values[3] = { shown.low, shown.mid, shown.high };
    const float* typical[3] = { oracle::typicalLow, oracle::typicalMid, oracle::typicalHigh };
    const char* names[3] = { "LOW", "MID", "HIGH" };
    auto yFor = [&box] (float v) { return box.getBottom() - box.getHeight() * juce::jlimit (0.0f, 1.0f, (v + 40.0f) / 40.0f); };
    const float slot = box.getWidth() / 3.0f;
    for (int i = 0; i < 3; ++i)
    {
        const juce::Rectangle<float> bar (box.getX() + (float) i * slot + (slot - 22.0f) * 0.5f, box.getY(), 22.0f, box.getHeight());
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRoundedRectangle (bar, 3.0f);
        // the usual range for this band, as a bracketed zone
        const juce::Rectangle<float> zone (bar.getX() - 5.0f, yFor (typical[i][1]), bar.getWidth() + 10.0f, yFor (typical[i][0]) - yFor (typical[i][1]));
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.fillRect (zone);
        theme::drawBrackets (g, zone, 4.0f, juce::Colours::white.withAlpha (0.6f));
        if (values[i] > -40.0f)
        {
            const bool inside = values[i] >= typical[i][0] && values[i] <= typical[i][1];
            g.setColour (inside ? theme::cyan : theme::amber);
            g.fillRoundedRectangle (bar.withTop (yFor (values[i])).reduced (4.0f, 0.0f), 3.0f);
        }
        g.setColour (theme::lilac);
        g.setFont (theme::display (10.0f, 0.12f));
        g.drawText (names[i], juce::Rectangle<float> (box.getX() + (float) i * slot, box.getBottom() + 6.0f, slot, 13.0f), juce::Justification::centred);
    }
}
