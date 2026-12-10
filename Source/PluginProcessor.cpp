#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

namespace
{
constexpr float lowCutHz[] = { 0.0f, 20.0f, 30.0f, 40.0f };
constexpr float monoBassHz[] = { 0.0f, 80.0f, 120.0f, 200.0f };
constexpr float attackMs[] = { 1.0f, 3.0f, 10.0f, 30.0f };
constexpr float releaseMs[] = { 100.0f, 220.0f, 450.0f, 800.0f };
constexpr float limReleaseMs[] = { 50.0f, 120.0f, 300.0f };
}

APVTS::ParameterLayout MonarchProcessor::createLayout()
{
    using Float = juce::AudioParameterFloat;
    using Choice = juce::AudioParameterChoice;
    using Range = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    APVTS::ParameterLayout layout;
    auto addFloat = [&layout] (const char* id, const char* name, Range range, float def, const char* unit)
    {
        layout.add (std::make_unique<Float> (juce::ParameterID { id, 1 }, name, range, def, Attr().withLabel (unit)));
    };
    auto addChoice = [&layout] (const char* id, const char* name, juce::StringArray items, int def)
    {
        layout.add (std::make_unique<Choice> (juce::ParameterID { id, 1 }, name, items, def));
    };

    addFloat ("power", "Power", Range (0.0f, 100.0f, 0.1f), 25.0f, "");
    addFloat ("trim", "Input Trim", Range (-12.0f, 12.0f, 0.1f), 0.0f, "dB");
    addFloat ("low", "Low", Range (-6.0f, 6.0f, 0.1f), 0.0f, "dB");
    addFloat ("tilt", "Tilt", Range (-6.0f, 6.0f, 0.1f), 0.0f, "dB");
    addFloat ("air", "Air", Range (-6.0f, 6.0f, 0.1f), 0.0f, "dB");
    addChoice ("lowcut", "Low Cut", { "OFF", "20", "30", "40" }, 0);
    addFloat ("glue", "Glue", Range (0.0f, 100.0f, 0.1f), 20.0f, "%");
    addFloat ("gluemix", "Glue Mix", Range (0.0f, 100.0f, 1.0f), 100.0f, "%");
    addChoice ("attack", "Glue Attack", { "1", "3", "10", "30" }, 3);
    addChoice ("release", "Glue Release", { "100", "220", "450", "800" }, 1);
    addFloat ("aura", "Aura", Range (0.0f, 100.0f, 0.1f), 10.0f, "%");
    addChoice ("auramode", "Aura Mode", { "TAPE", "TUBE", "CLIP" }, 0);
    addFloat ("width", "Width", Range (0.0f, 200.0f, 1.0f), 100.0f, "%");
    addChoice ("monobass", "Mono Bass", { "OFF", "80", "120", "200" }, 0);
    addFloat ("ceiling", "Ceiling", Range (-6.0f, 0.0f, 0.1f), -1.0f, "dB");
    addChoice ("limrelease", "Limiter Release", { "FAST", "MED", "SLOW" }, 1);
    addFloat ("target", "Target", Range (-16.0f, -6.0f, 0.5f), -10.0f, "LUFS");
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "match", 1 }, "Level Match", false));
    return layout;
}

MonarchProcessor::MonarchProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MONARCH", createLayout())
{
    pPower = raw ("power");     pTrim = raw ("trim");         pLow = raw ("low");           pTilt = raw ("tilt");
    pAir = raw ("air");         pLowCut = raw ("lowcut");     pGlue = raw ("glue");         pGlueMix = raw ("gluemix");
    pAttack = raw ("attack");   pRelease = raw ("release");   pAura = raw ("aura");         pAuraMode = raw ("auramode");
    pWidth = raw ("width");     pMonoBass = raw ("monobass"); pCeiling = raw ("ceiling");   pLimRelease = raw ("limrelease");
    pBypass = raw ("bypass");
    pMatch = raw ("match");
}

bool MonarchProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono())
        && out == layouts.getMainInputChannelSet();
}

void MonarchProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= monarch::numPresets)
        return;
    currentPreset = index;
    const auto& preset = monarch::presets[index];
    for (size_t i = 0; i < std::size (monarch::presetParamIds); ++i)
        if (auto* param = apvts.getParameter (monarch::presetParamIds[i]))
            param->setValueNotifyingHost (param->convertTo0to1 (preset.values[i]));
}

const juce::String MonarchProcessor::getProgramName (int index)
{
    return index >= 0 && index < monarch::numPresets ? monarch::presets[index].name : "";
}

void MonarchProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock,
                                        (juce::uint32) juce::jmax (1, getTotalNumOutputChannels()) };
    for (auto* f : { &lowCut, &lowShelf, &tiltLow, &tiltHigh, &airShelf })
        f->prepare (spec);
    sideHighpass.reset();
    limiter.prepare (sampleRate, (int) spec.numChannels);
    setLatencySamples (limiter.getLatency());
    glue.prepare (sampleRate);
    loudness.prepare (sampleRate, (int) spec.numChannels);
    loudnessIn.prepare (sampleRate, (int) spec.numChannels);
    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (spec.numChannels, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR);
    oversampler->initProcessing ((size_t) samplesPerBlock);
    meterCopy.setSize ((int) spec.numChannels, samplesPerBlock);
    matchGain.reset (sampleRate, 0.1);
    matchGain.setCurrentAndTargetValue (1.0f);
    matchDb = 0.0f;
    dry.setSize ((int) spec.numChannels, samplesPerBlock);

    for (auto* v : { &drive, &width, &auraMix, &glueMix })
        v->reset (sampleRate, 0.05);
    drive.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pTrim->load() + pPower->load() * 0.01f * maxDriveDb));
    width.setCurrentAndTargetValue (pWidth->load() * 0.01f);
    auraMix.setCurrentAndTargetValue (pAura->load() * 0.01f);
    glueMix.setCurrentAndTargetValue (pGlueMix->load() * 0.01f);
    lastLow = lastTilt = lastAir = 1000.0f;
    lastLowCut = lastMonoBass = lastAttack = lastRelease = lastLimRelease = -1;
    std::fill (std::begin (dcIn), std::end (dcIn), 0.0f);
    std::fill (std::begin (dcOut), std::end (dcOut), 0.0f);
}

void MonarchProcessor::updateFilters()
{
    using Coefs = juce::dsp::IIR::Coefficients<float>;
    auto gain = [] (float db) { return juce::Decibels::decibelsToGain (db); };

    if (const int i = (int) pLowCut->load(); i != lastLowCut)
    {
        lastLowCut = i;
        if (i > 0) *lowCut.state = *Coefs::makeHighPass (sr, lowCutHz[i], 0.707f);
    }
    if (const float v = pLow->load(); std::abs (v - lastLow) > 0.01f)
    {
        lastLow = v;
        *lowShelf.state = *Coefs::makeLowShelf (sr, 90.0f, 0.707f, gain (v));
    }
    if (const float v = pTilt->load(); std::abs (v - lastTilt) > 0.01f)
    {
        lastTilt = v; // opposite shelves around ~650 Hz; positive = brighter
        *tiltLow.state = *Coefs::makeLowShelf (sr, 650.0f, 0.5f, gain (-v * 0.5f));
        *tiltHigh.state = *Coefs::makeHighShelf (sr, 650.0f, 0.5f, gain (v * 0.5f));
    }
    if (const float v = pAir->load(); std::abs (v - lastAir) > 0.01f)
    {
        lastAir = v;
        *airShelf.state = *Coefs::makeHighShelf (sr, 9000.0f, 0.707f, gain (v));
    }
    if (const int i = (int) pMonoBass->load(); i != lastMonoBass)
    {
        lastMonoBass = i;
        if (i > 0) sideHighpass.coefficients = Coefs::makeHighPass (sr, monoBassHz[i], 0.707f);
    }
    const int a = (int) pAttack->load(), r = (int) pRelease->load();
    if (a != lastAttack || r != lastRelease)
    {
        lastAttack = a;
        lastRelease = r;
        glue.setTimes (attackMs[a], releaseMs[r]);
    }
    if (const int i = (int) pLimRelease->load(); i != lastLimRelease)
    {
        lastLimRelease = i;
        limiter.setRelease (limReleaseMs[i]);
    }
}

void MonarchProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int chans = buffer.getNumChannels();
    if (n == 0 || chans == 0)
        return;

    for (int c = 0; c < 2; ++c)
        inPeak[c].store (buffer.getMagnitude (juce::jmin (c, chans - 1), 0, n));

    loudnessIn.process (buffer);
    const bool active = pBypass->load() < 0.5f;
    float gr = 0.0f;
    if (! active)
    {
        // LEVEL MATCH: play the untouched signal at the processed loudness, so louder does not read as better.
        matchGain.setTargetValue (pMatch->load() > 0.5f ? juce::Decibels::decibelsToGain (juce::jlimit (-24.0f, 24.0f, matchDb)) : 1.0f);
        matchGain.applyGain (buffer, n);
    }
    else
    {
        updateFilters();

        // TRIM + POWER: gain into the chain.
        drive.setTargetValue (juce::Decibels::decibelsToGain (pTrim->load() + pPower->load() * 0.01f * maxDriveDb));
        drive.applyGain (buffer, n);

        // TONE
        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        if (lastLowCut > 0)
            lowCut.process (ctx);
        lowShelf.process (ctx);
        tiltLow.process (ctx);
        tiltHigh.process (ctx);
        airShelf.process (ctx);

        // GLUE: one knob moves threshold and ratio together; half the reduction is made up. MIX blends in the dry signal.
        dry.setSize (chans, n, false, false, true);
        for (int c = 0; c < chans; ++c)
            dry.copyFrom (c, 0, buffer, c, 0, n);
        const float g = pGlue->load() * 0.01f;
        const float threshold = -6.0f - 18.0f * g;
        const float ratio = 1.0f + 3.0f * g;
        const float makeup = 0.5f * -threshold * (1.0f - 1.0f / ratio) * g;
        glueMix.setTargetValue (pGlueMix->load() * 0.01f);
        gr = glue.process (buffer, threshold, ratio, makeup) * glueMix.getTargetValue();

        // AURA (saturation, three characters) and WIDTH (mid/side, with optional mono bass).
        auraMix.setTargetValue (pAura->load() * 0.01f);
        width.setTargetValue (pWidth->load() * 0.01f);
        const int mode = (int) pAuraMode->load();
        constexpr float k = 2.5f;
        const float norm = 1.0f / std::tanh (k), normNeg = 1.0f / std::tanh (k * 0.6f);
        auto saturate = [=] (float x)
        {
            if (mode == 1) return x >= 0.0f ? std::tanh (k * x) * norm : std::tanh (k * 0.6f * x) * normNeg; // TUBE: asymmetric
            if (mode == 2) { const float v = juce::jlimit (-1.0f, 1.0f, x * 1.4f); return 1.5f * v - 0.5f * v * v * v; } // CLIP
            return std::tanh (k * x) * norm;                                                                    // TAPE
        };
        float* ch[2] = { buffer.getWritePointer (0), chans > 1 ? buffer.getWritePointer (1) : nullptr };
        for (int i = 0; i < n; ++i)
        {
            const float gm = glueMix.getNextValue();
            const float mix = auraMix.getNextValue();
            const float w = width.getNextValue();
            for (int c = 0; c < chans && c < 2; ++c)
            {
                float x = dry.getSample (c, i) + gm * (ch[c][i] - dry.getSample (c, i));
                x += mix * (saturate (x) - x);
                if (mode == 1) // the asymmetric curve adds DC; remove it
                {
                    const float y = x - dcIn[c] + 0.9995f * dcOut[c];
                    dcIn[c] = x;
                    dcOut[c] = y;
                    x = y;
                }
                ch[c][i] = x;
            }
            if (ch[1] != nullptr)
            {
                const float mid = 0.5f * (ch[0][i] + ch[1][i]);
                float side = 0.5f * (ch[0][i] - ch[1][i]);
                if (lastMonoBass > 0)
                    side = sideHighpass.processSample (side);
                side *= w;
                ch[0][i] = mid + side;
                ch[1][i] = mid - side;
            }
        }

        // CEILING: look-ahead limiter. The clamp after it is only a safety net and should never engage.
        const float ceilingDb = pCeiling->load();
        gr += limiter.process (buffer, ceilingDb);
        const float ceilingGain = juce::Decibels::decibelsToGain (ceilingDb);
        for (int c = 0; c < chans; ++c)
            juce::FloatVectorOperations::clip (buffer.getWritePointer (c), buffer.getReadPointer (c), -ceilingGain, ceilingGain, n);
    }

    loudness.process (buffer);
    lufs.store (loudness.getLufs());
    if (active && loudness.getLufs() > -60.0f && loudnessIn.getLufs() > -60.0f)
        matchDb = loudness.getLufs() - loudnessIn.getLufs();

    // true peak (meter only) and stereo correlation
    if (oversampler != nullptr && n <= meterCopy.getNumSamples() && chans <= meterCopy.getNumChannels())
    {
        for (int c = 0; c < chans; ++c)
            meterCopy.copyFrom (c, 0, buffer, c, 0, n);
        juce::dsp::AudioBlock<float> copyBlock (meterCopy.getArrayOfWritePointers(), (size_t) chans, (size_t) n);
        const auto up = oversampler->processSamplesUp (copyBlock);
        float tp = 0.0f;
        for (size_t c = 0; c < up.getNumChannels(); ++c)
        {
            const auto range = juce::FloatVectorOperations::findMinAndMax (up.getChannelPointer (c), (int) up.getNumSamples());
            tp = juce::jmax (tp, -range.getStart(), range.getEnd());
        }
        truePeakDb.store (juce::Decibels::gainToDecibels (tp, -100.0f));
    }
    if (chans > 1)
    {
        double lr = 0.0, ll = 0.0, rr = 0.0;
        const auto* a = buffer.getReadPointer (0);
        const auto* b = buffer.getReadPointer (1);
        for (int i = 0; i < n; ++i) { lr += a[i] * b[i]; ll += a[i] * a[i]; rr += b[i] * b[i]; }
        if (ll * rr > 1.0e-12)
            correlation.store ((float) (lr / std::sqrt (ll * rr)));
    }
    for (int c = 0; c < 2; ++c)
        outPeak[c].store (buffer.getMagnitude (juce::jmin (c, chans - 1), 0, n));
    outPeakDb.store (juce::Decibels::gainToDecibels (buffer.getMagnitude (0, n), -100.0f));
    reductionDb.store (gr);

    const auto* l = buffer.getReadPointer (0);
    const auto* r = buffer.getReadPointer (chans > 1 ? 1 : 0);
    for (int i = 0; i < n; ++i)
        pushSpectrumSample (0.5f * (l[i] + r[i]));
}

void MonarchProcessor::pushSpectrumSample (float s)
{
    fifo[fifoIndex++] = s;
    if (fifoIndex == fftSize)
    {
        fifoIndex = 0;
        const juce::SpinLock::ScopedTryLockType lock (spectrumLock);
        if (lock.isLocked())
        {
            std::copy (std::begin (fifo), std::end (fifo), std::begin (ready));
            blockReady.store (true);
        }
    }
}

bool MonarchProcessor::pullSpectrumBlock (float* dest)
{
    if (! blockReady.load())
        return false;
    const juce::SpinLock::ScopedLockType lock (spectrumLock);
    std::copy (std::begin (ready), std::end (ready), dest);
    blockReady.store (false);
    return true;
}

void MonarchProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void MonarchProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            currentPreset = juce::jlimit (0, monarch::numPresets - 1, (int) state.getProperty ("preset", 0));
            apvts.replaceState (state);
            // Push every restored value back through its parameter. Without this, an on/off parameter a host
            // had left at an in-between value keeps that value, because the stored state looks unchanged.
            for (auto* param : getParameters())
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
                    ranged->setValueNotifyingHost (ranged->convertTo0to1 (apvts.getRawParameterValue (ranged->getParameterID())->load()));
        }
}

juce::AudioProcessorEditor* MonarchProcessor::createEditor() { return new MonarchEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MonarchProcessor(); }
