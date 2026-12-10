#include "SpecterEditor.h"

namespace
{
constexpr int W = 1200, H = 716, fps = 30;
constexpr float pi = juce::MathConstants<float>::pi;

const juce::Rectangle<int> hud { 56, 74, 548, 244 }, scopeArea { 74, 124, 356, 150 }, meterArea { 1112, 98, 32, 190 };
constexpr int moduleY = 330, moduleH = 294;
struct Module { int x, w; const char* title; const char* kind; };
const Module modules[] = { { 56, 372, "OSC", "SOUND SOURCE" }, { 438, 150, "FILTER", "" }, { 598, 196, "AMP", "ENVELOPE" },
                           { 804, 170, "MOD", "MOVEMENT" }, { 984, 160, "FX", "SPACE" } };
const juce::Rectangle<int> filterCurve { 438 + 14, moduleY + 214, 122, 66 }, envGraph { 598 + 14, moduleY + 236, 168, 44 };

juce::String format (const juce::String& id, double v)
{
    if (id == "cutoff") return v >= 1000.0 ? juce::String (v / 1000.0, 1) + "k" : juce::String (juce::roundToInt (v));
    if (id == "fatk" || id == "fdec" || id == "attack" || id == "decay" || id == "release")
        return v < 1.0 ? juce::String (juce::roundToInt (v * 1000.0)) + "ms" : juce::String (v, 1) + "s";
    if (id == "osc2semi" || id == "osc2fine" || id == "envamt") return (v > 0.4 ? "+" : "") + juce::String (juce::roundToInt (v));
    if (id == "lforate") return juce::String (v, 1);
    if (id == "level")   return juce::String (v, 1);
    if (id == "glide")   return juce::String (juce::roundToInt (v));
    return juce::String (juce::roundToInt (v));
}

void label (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> r, juce::Colour colour = theme::lilac,
            juce::Justification just = juce::Justification::centred)
{
    g.setColour (colour);
    g.setFont (theme::display (10.0f, 0.16f));
    g.drawText (text, r, just);
}
}

SpecterEditor::Knob& SpecterEditor::addKnob (const juce::String& id, const juce::String& text, int cx, int y, int size, const juce::String& kind)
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
    s.getProperties().set ("bipolar", id == "osc2semi" || id == "osc2fine" || id == "envamt");
    s.setBounds (cx - size / 2, y, size, size);
    addAndMakeVisible (s);
    auto* param = proc.apvts.getParameter (id);
    k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, s);
    s.textFromValueFunction = [id] (double v) { return format (id, v); };
    s.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    return *k;
}

void SpecterEditor::addSelector (const juce::String& id, const juce::String& text, juce::Rectangle<int> bounds)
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

SpecterEditor::SpecterEditor (SpecterProcessor& p)
    : AudioProcessorEditor (p), proc (p), keys (p.keyboard, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);
    setSize (W, H);

    // top row
    addKnob ("cutoff", "CUTOFF", 810, 72, 212, "encoder").slider.getProperties().set ("caption", "CUTOFF");
    addKnob ("reso", "RESO", 962, 92, 68);
    addKnob ("envamt", "ENV AMT", 962, 196, 68);
    addKnob ("level", "LEVEL", 1052, 92, 68);

    const int rowA = moduleY + 54, rowB = moduleY + 138, selY = moduleY + 242;
    // OSC
    addSelector ("osc1wave", "OSC 1", { 70, moduleY + 68, 168, 28 });
    addSelector ("osc2wave", "OSC 2", { 246, moduleY + 68, 168, 28 });
    const int oscY = moduleY + 112;
    int x = 56 + 40;
    for (auto [id, text] : { std::pair { "oscmix", "MIX" }, { "osc2semi", "SEMI" }, { "osc2fine", "FINE" }, { "fm", "FM" }, { "detune", "DETUNE" } })
    {
        addKnob (id, text, x, oscY, 60);
        x += 73;
    }
    addSelector ("unison", "UNISON VOICES", { 70, moduleY + 228, 168, 28 });
    addKnob ("sub", "SUB", 56 + 240, moduleY + 204, 56);
    addKnob ("noise", "NOISE", 56 + 318, moduleY + 204, 56);
    // FILTER
    addKnob ("fatk", "ATTACK", 438 + 42, rowA, 60);
    addKnob ("fdec", "DECAY", 438 + 108, rowA, 60);
    addSelector ("ftype", "TYPE", { 438 + 14, moduleY + 164, 122, 28 });
    // AMP
    addKnob ("attack", "ATTACK", 598 + 54, rowA, 60);   addKnob ("decay", "DECAY", 598 + 142, rowA, 60);
    addKnob ("sustain", "SUSTAIN", 598 + 54, rowB, 60); addKnob ("release", "RELEASE", 598 + 142, rowB, 60);
    // MOD
    addKnob ("lforate", "LFO RATE", 804 + 46, rowA, 60); addKnob ("lfodepth", "DEPTH", 804 + 124, rowA, 60);
    addKnob ("glide", "GLIDE", 804 + 46, rowB, 60);
    addSelector ("lfodest", "LFO TARGET", { 804 + 14, selY, 142, 28 });
    // FX
    addKnob ("drive", "DRIVE", 984 + 44, rowA, 60);  addKnob ("chorus", "CHORUS", 984 + 116, rowA, 60);
    addKnob ("delay", "DELAY", 984 + 44, rowB, 60);  addKnob ("reverb", "REVERB", 984 + 116, rowB, 60);

    for (auto* b : { &prev, &next, &mono })
        addAndMakeVisible (*b);
    prev.setBounds (614, 98, 36, 34);
    next.setBounds (654, 98, 36, 34);
    prev.setTitle ("Previous instrument");
    next.setTitle ("Next instrument");
    prev.onClick = [this] { stepPreset (-1); };
    next.onClick = [this] { stepPreset (1); };
    mono.setClickingTogglesState (true);
    mono.setBounds (804 + 92, rowB + 12, 64, 34);
    monoAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "mono", mono);

    keys.setBounds (56, 634, 1088, 68);
    keys.setAvailableRange (24, 96);
    keys.setKeyWidth (1088.0f / 43.0f);
    keys.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffd9d2ea));
    keys.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff120e22));
    keys.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff120e22));
    keys.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, theme::cyan.withAlpha (0.35f));
    keys.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, theme::purple.withAlpha (0.85f));
    keys.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    keys.setTitle ("Keyboard");
    addAndMakeVisible (keys);

    renderPlate();
    startTimerHz (fps);
}

SpecterEditor::~SpecterEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void SpecterEditor::stepPreset (int delta)
{
    const int n = proc.getNumPrograms();
    proc.setCurrentProgram ((proc.getCurrentProgram() + delta + n) % n);
}

void SpecterEditor::renderPlate()
{
    plate = juce::Image (juce::Image::ARGB, W, H, true);
    juce::Graphics g (plate);

    g.setGradientFill ({ theme::ground, 0.0f, 0.0f, theme::groundLow, 0.0f, (float) H, false });
    g.fillAll();
    g.setGradientFill ({ theme::cyan.withAlpha (0.13f), 810.0f, 178.0f, theme::cyan.withAlpha (0.0f), 810.0f, 540.0f, true });
    g.fillAll();
    g.setGradientFill ({ theme::purple.withAlpha (0.14f), 300.0f, 200.0f, theme::purple.withAlpha (0.0f), 300.0f, 600.0f, true });
    g.fillAll();
    g.setColour (juce::Colours::white.withAlpha (0.045f));
    for (int y = 12; y < H; y += 24)
        for (int x = 12; x < W; x += 24)
            g.fillRect ((float) x, (float) y, 1.2f, 1.2f);
    for (float y : { 0.0f, (float) H - 2.0f })
    {
        juce::ColourGradient edge (theme::cyan.withAlpha (0.0f), 0.0f, y, theme::cyan.withAlpha (0.0f), (float) W, y, false);
        edge.addColour (0.3, theme::purple.withAlpha (0.9f));
        edge.addColour (0.7, theme::cyan.withAlpha (0.9f));
        g.setGradientFill (edge);
        g.fillRect (0.0f, y, (float) W, 2.0f);
    }
    theme::drawBrackets (g, juce::Rectangle<float> (14.0f, 12.0f, (float) W - 28.0f, (float) H - 24.0f), 22.0f, theme::cyan.withAlpha (0.7f));

    g.setFont (theme::heavy (27.0f, 0.3f));
    for (float spread : { 3.0f, 1.5f })
    {
        g.setColour (theme::cyan.withAlpha (0.30f));
        g.drawText ("SPECTER", juce::Rectangle<float> (56.0f - spread, 18.0f, 320.0f, 42.0f), juce::Justification::centredLeft);
        g.drawText ("SPECTER", juce::Rectangle<float> (56.0f + spread, 18.0f, 320.0f, 42.0f), juce::Justification::centredLeft);
    }
    g.setColour (juce::Colours::white);
    g.drawText ("SPECTER", 56, 18, 320, 42, juce::Justification::centredLeft);
    g.setColour (theme::muted);
    g.setFont (theme::body (14.0f).withExtraKerningFactor (0.22f));
    g.drawText ("POLY SYNTHESIZER", 288, 20, 220, 38, juce::Justification::centredLeft);
    label (g, "S-1", { 440, 20, 60, 38 }, theme::cyan, juce::Justification::centredLeft);
    label (g, juce::String (specter::numPresets) + " INSTRUMENTS LOADED", { 844, 20, 300, 38 }, theme::muted, juce::Justification::centredRight);
    g.setGradientFill ({ theme::cyan.withAlpha (0.6f), 56.0f, 64.0f, theme::cyan.withAlpha (0.0f), 1144.0f, 64.0f, false });
    g.fillRect (56.0f, 64.0f, 1088.0f, 1.0f);

    theme::drawGlass (g, hud.toFloat(), 18.0f);
    theme::drawBrackets (g, hud.toFloat().reduced (6.0f), 12.0f, theme::cyan.withAlpha (0.5f));
    label (g, "INSTRUMENT", { 606, 78, 92, 16 });
    label (g, "VOICES", { 606, 150, 92, 16 });
    theme::drawWindow (g, { 616.0f, 170.0f, 72.0f, 40.0f });
    label (g, "OUT", { 1104, 78, 48, 16 });

    for (const auto& m : modules)
    {
        const juce::Rectangle<float> r ((float) m.x, (float) moduleY, (float) m.w, (float) moduleH);
        theme::drawGlass (g, r);
        g.setColour (theme::cyan);
        g.fillRect (r.getX() + 14.0f, r.getY() + 16.0f, 3.0f, 12.0f);
        g.setColour (juce::Colours::white);
        g.setFont (theme::display (14.0f, 0.22f));
        g.drawText (m.title, r.withTrimmedLeft (26.0f).withHeight (44.0f), juce::Justification::centredLeft);
        g.setColour (theme::muted);
        g.setFont (theme::body (11.5f).withExtraKerningFactor (0.08f));
        g.drawText (m.kind, r.withTrimmedRight (22.0f).withHeight (44.0f), juce::Justification::centredRight);
    }
    for (auto* k : knobs)
        if (k->id != "cutoff")
            label (g, k->label, { k->slider.getBounds().getCentreX() - 45, k->slider.getBottom() + 3, 90, 13 });
    for (auto* s : selectors)
        label (g, s->label, s->control->getBounds().translated (0, -16).withHeight (13), theme::lilac, juce::Justification::centredLeft);
    theme::drawWindow (g, filterCurve.toFloat());
    theme::drawWindow (g, envGraph.toFloat());
}

void SpecterEditor::tick()
{
    lnf.phase += 1.0f / (float) fps;
    for (int c = 0; c < 2; ++c)
    {
        const float v = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (proc.outPeak[c].load(), -48.0f) + 48.0f) / 48.0f);
        meter[c] += (v - meter[c]) * (v > meter[c] ? 0.7f : 0.12f);
        meterHold[c] = juce::jmax (meter[c], meterHold[c] - 0.006f);
    }
    energy += (juce::jmax (meter[0], meter[1]) - energy) * 0.3f;
    lnf.glow = juce::jlimit (0.0f, 1.0f, 0.25f + 0.2f * (0.5f + 0.5f * std::sin (lnf.phase * 2.0f * pi / 3.4f)) + 0.55f * energy);
    if (! proc.pullScopeBlock (scope.data()))
        for (auto& v : scope)
            v *= 0.9f;
    repaint();
}

void SpecterEditor::paint (juce::Graphics& g)
{
    g.drawImageAt (plate, 0, 0);
    paintHud (g);
    paintMiniDisplays (g);

    g.setColour (theme::cyan);
    g.setFont (theme::mono (20.0f));
    g.drawText (juce::String (proc.activeVoices.load()).paddedLeft ('0', 2) + "/16", juce::Rectangle<int> (616, 170, 72, 40), juce::Justification::centred);

    for (int m = 0; m < 2; ++m)
    {
        const juce::Rectangle<float> bar ((float) meterArea.getX() + (float) m * 20.0f, (float) meterArea.getY(), 12.0f, (float) meterArea.getHeight());
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRoundedRectangle (bar, 2.0f);
        if (meter[m] > 0.005f)
        {
            juce::ColourGradient grad (theme::purple, 0.0f, bar.getBottom(), theme::red, 0.0f, bar.getY(), false);
            grad.addColour (0.55, theme::cyan);
            grad.addColour (0.86, theme::amber);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (bar.withTop (bar.getBottom() - bar.getHeight() * meter[m]), 2.0f);
        }
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.fillRect (bar.getX() - 1.0f, bar.getBottom() - bar.getHeight() * meterHold[m] - 1.0f, 14.0f, 1.5f);
    }
}

void SpecterEditor::paintHud (juce::Graphics& g)
{
    const auto s = hud.reduced (14, 10);
    const auto& preset = specter::presets[proc.getCurrentProgram()];

    g.setColour (theme::cyan);
    g.setFont (theme::mono (15.0f));
    g.drawText ("I" + juce::String (proc.getCurrentProgram() + 1).paddedLeft ('0', 2), s.getX() + 4, s.getY() + 4, 40, 26, juce::Justification::centredLeft);
    g.setColour (juce::Colours::white);
    g.setFont (theme::display (19.0f, 0.14f));
    g.drawText (preset.name, s.getX() + 44, s.getY() + 4, 320, 26, juce::Justification::centredLeft);
    g.setColour (theme::cyan);
    g.setFont (theme::mono (13.0f));
    g.drawText (preset.category, s.getRight() - 170, s.getY() + 4, 150, 26, juce::Justification::centredRight);

    // scope: find a rising zero crossing so the wave stands still
    const auto a = scopeArea.toFloat();
    g.setColour (theme::purple.withAlpha (0.22f));
    for (int i = 0; i <= 4; ++i)
        g.fillRect (a.getX(), a.getY() + a.getHeight() * (float) i / 4.0f, a.getWidth(), 1.0f);
    for (int i = 0; i <= 6; ++i)
        g.fillRect (a.getX() + a.getWidth() * (float) i / 6.0f, a.getY(), 1.0f, a.getHeight());
    int start = 0;
    for (int i = 1; i < SpecterProcessor::scopeSize / 2; ++i)
        if (scope[(size_t) i - 1] <= 0.0f && scope[(size_t) i] > 0.0f) { start = i; break; }
    juce::Path wave;
    const int span = SpecterProcessor::scopeSize / 2;
    for (int i = 0; i < span; ++i)
    {
        const float idle = 0.012f * std::sin (lnf.phase * 3.0f + (float) i * 0.05f);
        const float v = juce::jlimit (-1.0f, 1.0f, scope[(size_t) (start + i)] * 1.6f + idle);
        const juce::Point<float> p (a.getX() + a.getWidth() * (float) i / (float) (span - 1), a.getCentreY() - v * a.getHeight() * 0.48f);
        i == 0 ? wave.startNewSubPath (p) : wave.lineTo (p);
    }
    theme::strokeGlow (g, wave, theme::cyan, 1.6f);

    // sound summary
    const int rx = s.getX() + 372, rw = s.getRight() - 4 - rx;
    auto row = [&] (int y, const juce::String& name, const juce::String& v)
    {
        g.setColour (theme::muted);
        g.setFont (theme::mono (12.0f));
        g.drawText (name, rx, y, rw, 16, juce::Justification::centredLeft);
        g.setColour (theme::cyan);
        g.setFont (theme::mono (14.0f));
        g.drawText (v, rx, y, rw, 16, juce::Justification::centredRight);
    };
    const char* waves[] = { "SINE", "SAW", "SQR", "TRI" };
    const char* uni[] = { "1", "3", "5", "7" };
    row (s.getY() + 44, "OSC 1", waves[(int) value ("osc1wave")]);
    row (s.getY() + 64, "OSC 2", waves[(int) value ("osc2wave")]);
    row (s.getY() + 84, "UNISON", uni[(int) value ("unison")]);
    row (s.getY() + 104, "MODE", value ("mono") > 0.5f ? "MONO" : "POLY");
    row (s.getY() + 124, "CUTOFF Hz", juce::String (juce::roundToInt (value ("cutoff"))));
    row (s.getY() + 144, "LEVEL dB", juce::String (value ("level"), 1));

    g.setColour (theme::cyan.withAlpha (0.9f));
    g.setFont (theme::mono (12.0f));
    g.drawText (juce::String ("> PLAY THE KEYS BELOW OR SEND MIDI") + (std::fmod (lnf.phase, 1.0f) < 0.5f ? "_" : ""), s.getX() + 4, s.getBottom() - 22, 366, 18, juce::Justification::centredLeft);

    const float sweep = (float) hud.getY() + std::fmod (lnf.phase * 40.0f, (float) hud.getHeight());
    g.setGradientFill ({ theme::cyan.withAlpha (0.0f), 0.0f, sweep - 26.0f, theme::cyan.withAlpha (0.07f), 0.0f, sweep, false });
    g.fillRect ((float) hud.getX() + 1.0f, sweep - 26.0f, (float) hud.getWidth() - 20.0f, 26.0f);
}

void SpecterEditor::paintMiniDisplays (juce::Graphics& g)
{
    { // filter shape: a simple sketch of the response at the current cutoff, type and resonance
        const auto r = filterCurve.toFloat().reduced (5.0f);
        const float fc = value ("cutoff"), q = 0.707f + value ("reso") * 0.07f;
        const int type = (int) value ("ftype");
        juce::Path curve;
        for (int i = 0; i <= 60; ++i)
        {
            const float f = 20.0f * std::pow (1000.0f, (float) i / 60.0f);
            const float w = f / fc, den = std::sqrt ((1.0f - w * w) * (1.0f - w * w) + (w / q) * (w / q));
            const float mag = type == 1 ? (w / q) / den : type == 2 ? (w * w) / den : 1.0f / den;
            const float db = juce::jlimit (-36.0f, 18.0f, 20.0f * std::log10 (juce::jmax (1.0e-4f, mag)));
            const juce::Point<float> p (r.getX() + r.getWidth() * (float) i / 60.0f, r.getY() + r.getHeight() * (18.0f - db) / 54.0f);
            i == 0 ? curve.startNewSubPath (p) : curve.lineTo (p);
        }
        theme::strokeGlow (g, curve, theme::cyan, 1.5f);
    }
    { // amp envelope shape
        const auto r = envGraph.toFloat().reduced (6.0f);
        const float a = value ("attack"), d = value ("decay"), s = value ("sustain") * 0.01f, rel = value ("release");
        auto w = [] (float seconds) { return 0.08f + 0.92f * std::sqrt (juce::jmin (1.0f, seconds / 5.0f)); };
        const float unit = r.getWidth() / 3.6f;
        float x = r.getX();
        juce::Path env;
        env.startNewSubPath (x, r.getBottom());
        x += unit * w (a);          env.lineTo (x, r.getY());
        x += unit * w (d);          env.lineTo (x, r.getBottom() - s * r.getHeight());
        x += unit * 0.6f;           env.lineTo (x, r.getBottom() - s * r.getHeight());
        x += unit * w (rel);        env.lineTo (juce::jmin (x, r.getRight()), r.getBottom());
        theme::strokeGlow (g, env, theme::lilac, 1.5f);
    }
}
