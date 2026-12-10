#include "WardenEditor.h"

namespace
{
constexpr int W = 1200, H = 664, moduleY = 334, moduleH = 306;
const juce::Rectangle<int> hud { 56, 74, 548, 244 }, eqArea { 74, 122, 512, 164 }, meterArea { 1050, 98, 94, 190 };
const juce::Rectangle<int> gateBox { 56, moduleY, 150, moduleH }, eqBox { 216, moduleY, 430, moduleH },
                           compBox { 656, moduleY, 280, moduleH }, toneBox { 946, moduleY, 198, moduleH };

juce::String db (double v)      { return (v > 0.04 ? "+" : "") + juce::String (v, 1); }
juce::String hz (double v)      { return v >= 1000.0 ? juce::String (v / 1000.0, 1) + "k" : juce::String (juce::roundToInt (v)); }
juce::String ms (double v)      { return v < 10.0 ? juce::String (v, 1) : juce::String (juce::roundToInt (v)); }
juce::String gateText (double v) { return v <= -79.5 ? juce::String ("OFF") : juce::String (juce::roundToInt (v)); }
juce::String cutText (double v)  { return v <= 21.0 ? juce::String ("OFF") : juce::String (juce::roundToInt (v)); }
juce::String panText (double v)  { const int p = juce::roundToInt (v); return p == 0 ? juce::String ("C") : (p < 0 ? "L" : "R") + juce::String (std::abs (p)); }
}

WardenEditor::WardenEditor (WardenProcessor& p) : ConsoleEditor (p, p.apvts, W, H), proc (p)
{
    addKnob ("out", "OUTPUT", 810, 72, 212, db, true, "encoder");
    addKnob ("pan", "PAN", 968, 150, 76, panText, true);

    const int rowA = moduleY + 56, rowB = moduleY + 170;
    addKnob ("gate", "THRESHOLD", gateBox.getCentreX(), rowA, 76, gateText);
    const int eqX = eqBox.getX() + 60, eqStep = 103;
    addKnob ("hpf", "LOW CUT", eqX, rowA, 72, cutText);
    addKnob ("lowgain", "LOW", eqX + eqStep, rowA, 72, db, true);
    addKnob ("midgain", "MID", eqX + eqStep * 2, rowA, 72, db, true);
    addKnob ("highgain", "HIGH", eqX + eqStep * 3, rowA, 72, db, true);
    addKnob ("lowfreq", "FREQ", eqX + eqStep, rowB, 60, hz);
    addKnob ("midfreq", "FREQ", eqX + eqStep * 2, rowB, 60, hz);
    addKnob ("highfreq", "FREQ", eqX + eqStep * 3, rowB, 60, hz);
    addKnob ("midq", "MID Q", eqBox.getX() + 60, rowB, 60, [] (double v) { return juce::String (v, 1); });
    addKnob ("thresh", "THRESHOLD", compBox.getX() + 76, rowA, 76, [] (double v) { return juce::String (juce::roundToInt (v)); });
    addKnob ("makeup", "MAKEUP", compBox.getX() + 204, rowA, 76, db);
    addKnob ("catk", "ATTACK", compBox.getX() + 76, rowB - 6, 56, ms);
    addKnob ("crel", "RELEASE", compBox.getX() + 204, rowB - 6, 56, ms);
    addSelector ("ratio", "RATIO", { compBox.getX() + 14, moduleY + 264, compBox.getWidth() - 28, 28 });
    addKnob ("deess", "DE-ESS", toneBox.getX() + 54, rowA, 72);
    addKnob ("drive", "DRIVE", toneBox.getX() + 144, rowA, 72);

    addToggle ("bypass", "BYPASS", { 1040, 22, 104, 34 });
    for (auto* b : { &prev, &next })
        addAndMakeVisible (*b);
    prev.setBounds (614, 98, 36, 34);
    next.setBounds (654, 98, 36, 34);
    prev.setTitle ("Previous preset");
    next.setTitle ("Next preset");
    auto step = [this] (int d) { const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + d + n) % n); };
    prev.onClick = [step] { step (-1); };
    next.onClick = [step] { step (1); };

    juce::Graphics g (plate);
    drawBackdrop (g, "WARDEN", "MIXING CHANNEL", "W-1", theme::lilac, { 810.0f, 178.0f });
    theme::drawGlass (g, hud.toFloat(), 18.0f);
    theme::drawBrackets (g, hud.toFloat().reduced (6.0f), 12.0f, theme::cyan.withAlpha (0.5f));
    label (g, "TRACK TYPE", { 606, 78, 92, 16 });
    label (g, "IN", { 1050, 78, 30, 16 });
    label (g, "GR", { 1082, 78, 30, 16 });
    label (g, "OUT", { 1114, 78, 30, 16 });
    drawModule (g, gateBox, "GATE");
    drawModule (g, eqBox, "EQ", "FOUR BANDS");
    drawModule (g, compBox, "COMP", "COMPRESSOR");
    drawModule (g, toneBox, "TONE", "POLISH");
    drawControlLabels (g);
    label (g, "CLOSED", { gateBox.getX() + 14, moduleY + 196, gateBox.getWidth() - 28, 13 }, theme::muted, juce::Justification::centredLeft);
    label (g, "SIBILANCE CUT", { toneBox.getX() + 14, moduleY + 196, toneBox.getWidth() - 28, 13 }, theme::muted, juce::Justification::centredLeft);
}

void WardenEditor::advance()
{
    const float targets[5] = { levelFromGain (proc.inPeak[0].load()), levelFromGain (proc.inPeak[1].load()),
                               juce::jlimit (0.0f, 1.0f, proc.compReductionDb.load() / 18.0f),
                               levelFromGain (proc.outPeak[0].load()), levelFromGain (proc.outPeak[1].load()) };
    for (int i = 0; i < 5; ++i)
    {
        smooth (meter[i], targets[i], 0.7f, 0.12f);
        hold[i] = juce::jmax (meter[i], hold[i] - 0.006f);
    }
    smooth (gateShown, juce::jlimit (0.0f, 1.0f, proc.gateReductionDb.load() / 40.0f), 0.6f, 0.15f);
    smooth (essShown, juce::jlimit (0.0f, 1.0f, proc.deessReductionDb.load() / 12.0f), 0.6f, 0.15f);
    smooth (energy, juce::jmax (meter[3], meter[4]), 0.5f, 0.08f);
    lnf.glow = juce::jlimit (0.0f, 1.0f, 0.25f + 0.2f * (0.5f + 0.5f * std::sin (lnf.phase * 2.0f * pi / 3.4f)) + 0.55f * energy);

    if (proc.pullSpectrumBlock (fftData.data()))
    {
        std::fill (fftData.begin() + WardenProcessor::fftSize, fftData.end(), 0.0f);
        window.multiplyWithWindowingTable (fftData.data(), (size_t) WardenProcessor::fftSize);
        fft.performFrequencyOnlyForwardTransform (fftData.data());
        const float bins = (float) WardenProcessor::fftSize * 0.5f;
        for (int i = 0; i < numBars; ++i)
        {
            const int lo = (int) (2.0f * std::pow (bins / 2.5f, (float) i / (float) numBars));
            const int hi = juce::jmax (lo + 1, (int) (2.0f * std::pow (bins / 2.5f, (float) (i + 1) / (float) numBars)));
            float peak = 0.0f;
            for (int b = lo; b < hi && b < (int) bins; ++b)
                peak = juce::jmax (peak, fftData[(size_t) b]);
            const float level = juce::Decibels::gainToDecibels (peak / bins, -72.0f) + 12.0f * (float) i / (float) numBars;
            bars[(size_t) i] = juce::jmax (juce::jlimit (0.0f, 1.0f, (level + 72.0f) / 66.0f), bars[(size_t) i]);
        }
    }
    for (auto& b : bars)
        b *= 0.88f;
}

void WardenEditor::paint (juce::Graphics& g)
{
    g.drawImageAt (plate, 0, 0);
    paintEq (g);
    for (int m = 0; m < 5; ++m)
        drawMeter (g, { (float) meterArea.getX() + (float) m * 21.0f, (float) meterArea.getY(), 10.0f, (float) meterArea.getHeight() }, meter[m], hold[m], m == 2);

    // gate and de-ess activity bars
    auto bar = [&g] (juce::Rectangle<float> r, float amount)
    {
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (theme::amber);
        g.fillRoundedRectangle (r.withWidth (r.getWidth() * juce::jlimit (0.0f, 1.0f, amount)), 3.0f);
    };
    bar ({ (float) gateBox.getX() + 14.0f, (float) moduleY + 214.0f, (float) gateBox.getWidth() - 28.0f, 6.0f }, gateShown);
    bar ({ (float) toneBox.getX() + 14.0f, (float) moduleY + 214.0f, (float) toneBox.getWidth() - 28.0f, 6.0f }, essShown);
}

void WardenEditor::paintEq (juce::Graphics& g)
{
    const auto s = hud.reduced (14, 10);
    g.setColour (theme::cyan);
    g.setFont (theme::mono (15.0f));
    g.drawText ("T" + juce::String (proc.getCurrentProgram() + 1).paddedLeft ('0', 2), s.getX() + 4, s.getY() + 4, 40, 26, juce::Justification::centredLeft);
    g.setColour (juce::Colours::white);
    g.setFont (theme::display (19.0f, 0.14f));
    g.drawText (proc.getProgramName (proc.getCurrentProgram()), s.getX() + 44, s.getY() + 4, 320, 26, juce::Justification::centredLeft);
    g.setFont (theme::mono (13.0f));
    const bool bypassed = value ("bypass") > 0.5f;
    g.setColour (bypassed ? theme::amber : theme::cyan);
    g.drawText (bypassed ? "BYPASS" : "ACTIVE", s.getRight() - 170, s.getY() + 4, 150, 26, juce::Justification::centredRight);

    // grid: +/-12 dB vertically, 20 Hz to 20 kHz horizontally
    const auto a = eqArea.toFloat();
    auto xFor = [&a] (float f) { return a.getX() + a.getWidth() * std::log10 (f / 20.0f) / 3.0f; };
    g.setFont (theme::mono (10.0f));
    for (auto [f, text] : { std::pair { 50.0f, "50" }, { 100.0f, "100" }, { 200.0f, "200" }, { 500.0f, "500" }, { 1000.0f, "1k" },
                            { 2000.0f, "2k" }, { 5000.0f, "5k" }, { 10000.0f, "10k" } })
    {
        g.setColour (theme::purple.withAlpha (0.22f));
        g.fillRect (xFor (f), a.getY(), 1.0f, a.getHeight());
        g.setColour (theme::muted);
        g.drawText (text, juce::Rectangle<float> (xFor (f) - 20.0f, a.getBottom() + 2.0f, 40.0f, 12.0f), juce::Justification::centred);
    }
    for (int d = -12; d <= 12; d += 6)
    {
        g.setColour (theme::purple.withAlpha (d == 0 ? 0.5f : 0.22f));
        g.fillRect (a.getX(), a.getCentreY() - (float) d / 15.0f * a.getHeight() * 0.5f, a.getWidth(), 1.0f);
    }

    // spectrum of the processed track, behind the curve
    juce::Path spec;
    spec.startNewSubPath (a.getX(), a.getBottom());
    for (int i = 0; i < numBars; ++i)
        spec.lineTo (a.getX() + a.getWidth() * (float) i / (float) (numBars - 1), a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, bars[(size_t) i]));
    spec.lineTo (a.getRight(), a.getBottom());
    spec.closeSubPath();
    g.setGradientFill ({ theme::purple.withAlpha (0.35f), a.getX(), a.getY(), theme::purple.withAlpha (0.03f), a.getX(), a.getBottom(), false });
    g.fillPath (spec.createPathWithRoundedCorners (6.0f));

    // the exact EQ response, from the same filter stages the audio runs through
    const double rate = proc.currentSampleRate();
    WardenProcessor::Coefs::Ptr stage[4];
    for (int i = 0; i < 4; ++i)
        stage[i] = proc.makeStage (i, rate);
    juce::Path curve;
    for (int i = 0; i <= 160; ++i)
    {
        const double f = 20.0 * std::pow (1000.0, (double) i / 160.0);
        double mag = 1.0;
        for (int st = proc.lowCutActive() ? 0 : 1; st < 4; ++st)
            mag *= stage[st]->getMagnitudeForFrequency (juce::jmin (f, rate * 0.49), rate);
        const float level = juce::jlimit (-15.0f, 15.0f, (float) juce::Decibels::gainToDecibels (mag, -60.0));
        const juce::Point<float> p (a.getX() + a.getWidth() * (float) i / 160.0f, a.getCentreY() - level / 15.0f * a.getHeight() * 0.5f);
        i == 0 ? curve.startNewSubPath (p) : curve.lineTo (p);
    }
    theme::strokeGlow (g, curve, bypassed ? theme::muted : theme::cyan, 1.8f);

    const float sweep = (float) hud.getY() + std::fmod (lnf.phase * 40.0f, (float) hud.getHeight());
    g.setGradientFill ({ theme::cyan.withAlpha (0.0f), 0.0f, sweep - 26.0f, theme::cyan.withAlpha (0.07f), 0.0f, sweep, false });
    g.fillRect ((float) hud.getX() + 1.0f, sweep - 26.0f, (float) hud.getWidth() - 20.0f, 26.0f);
}
