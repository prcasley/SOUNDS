#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout MonarchProcessor::createLayout()
{
    using Float = juce::AudioParameterFloat;
    using Range = juce::NormalisableRange<float>;
    APVTS::ParameterLayout layout;

    layout.add (std::make_unique<Float> (juce::ParameterID { "power", 1 }, "Power", Range (0.0f, 100.0f, 0.1f), 25.0f));
    layout.add (std::make_unique<Float> (juce::ParameterID { "tilt", 1 }, "Tilt", Range (-6.0f, 6.0f, 0.1f), 0.0f,
                                         juce::AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<Float> (juce::ParameterID { "glue", 1 }, "Glue", Range (0.0f, 100.0f, 0.1f), 20.0f,
                                         juce::AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<Float> (juce::ParameterID { "aura", 1 }, "Aura", Range (0.0f, 100.0f, 0.1f), 10.0f,
                                         juce::AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<Float> (juce::ParameterID { "width", 1 }, "Width", Range (0.0f, 200.0f, 1.0f), 100.0f,
                                         juce::AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<Float> (juce::ParameterID { "ceiling", 1 }, "Ceiling", Range (-6.0f, 0.0f, 0.1f), -1.0f,
                                         juce::AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<Float> (juce::ParameterID { "target", 1 }, "Target", Range (-16.0f, -6.0f, 0.5f), -10.0f,
                                         juce::AudioParameterFloatAttributes().withLabel ("LUFS")));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false));
    return layout;
}

MonarchProcessor::MonarchProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MONARCH", createLayout())
{
    pPower = apvts.getRawParameterValue ("power");
    pTilt = apvts.getRawParameterValue ("tilt");
    pGlue = apvts.getRawParameterValue ("glue");
    pAura = apvts.getRawParameterValue ("aura");
    pWidth = apvts.getRawParameterValue ("width");
    pCeiling = apvts.getRawParameterValue ("ceiling");
    pBypass = apvts.getRawParameterValue ("bypass");
}

bool MonarchProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono())
        && out == layouts.getMainInputChannelSet();
}

void MonarchProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock,
                                        (juce::uint32) juce::jmax (1, getTotalNumOutputChannels()) };
    lowShelf.prepare (spec);
    highShelf.prepare (spec);
    limiter.prepare (spec);
    limiter.setRelease (120.0f);
    glue.prepare (sampleRate);
    loudness.prepare (sampleRate, (int) spec.numChannels);

    drive.reset (sampleRate, 0.05);
    width.reset (sampleRate, 0.05);
    auraMix.reset (sampleRate, 0.05);
    drive.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pPower->load() * 0.01f * maxDriveDb));
    width.setCurrentAndTargetValue (pWidth->load() * 0.01f);
    auraMix.setCurrentAndTargetValue (pAura->load() * 0.01f);
    lastTilt = 1000.0f;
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

    const bool bypassed = pBypass->load() > 0.5f;
    float gr = 0.0f;

    if (! bypassed)
    {
        // POWER: gain into the chain.
        drive.setTargetValue (juce::Decibels::decibelsToGain (pPower->load() * 0.01f * maxDriveDb));
        drive.applyGain (buffer, n);

        // TILT: opposite shelves around ~650 Hz. Positive = brighter.
        const float tilt = pTilt->load();
        if (std::abs (tilt - lastTilt) > 0.01f)
        {
            lastTilt = tilt;
            using Coefs = juce::dsp::IIR::Coefficients<float>;
            *lowShelf.state = *Coefs::makeLowShelf (sr, 650.0f, 0.5f, juce::Decibels::decibelsToGain (-tilt * 0.5f));
            *highShelf.state = *Coefs::makeHighShelf (sr, 650.0f, 0.5f, juce::Decibels::decibelsToGain (tilt * 0.5f));
        }
        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        lowShelf.process (ctx);
        highShelf.process (ctx);

        // GLUE: one knob moves threshold and ratio together; half the reduction is made up.
        const float g = pGlue->load() * 0.01f;
        const float threshold = -6.0f - 18.0f * g;
        const float ratio = 1.0f + 3.0f * g;
        const float makeup = 0.5f * -threshold * (1.0f - 1.0f / ratio) * g;
        gr = glue.process (buffer, threshold, ratio, makeup);

        // AURA: tanh saturation blended in. WIDTH: mid/side balance.
        auraMix.setTargetValue (pAura->load() * 0.01f);
        width.setTargetValue (pWidth->load() * 0.01f);
        constexpr float k = 2.5f;
        const float norm = 1.0f / std::tanh (k);
        auto* l = buffer.getWritePointer (0);
        auto* r = chans > 1 ? buffer.getWritePointer (1) : nullptr;
        for (int i = 0; i < n; ++i)
        {
            const float mix = auraMix.getNextValue();
            const float w = width.getNextValue();
            l[i] += mix * (std::tanh (k * l[i]) * norm - l[i]);
            if (r != nullptr)
            {
                r[i] += mix * (std::tanh (k * r[i]) * norm - r[i]);
                const float mid = 0.5f * (l[i] + r[i]);
                const float side = 0.5f * (l[i] - r[i]) * w;
                l[i] = mid + side;
                r[i] = mid - side;
            }
        }

        // CEILING: limiter, then a hard safety clamp so nothing ever exceeds the ceiling.
        const float ceilingDb = pCeiling->load();
        const float before = buffer.getMagnitude (0, n);
        limiter.setThreshold (ceilingDb);
        limiter.process (ctx);
        const float ceilingGain = juce::Decibels::decibelsToGain (ceilingDb);
        for (int c = 0; c < chans; ++c)
            juce::FloatVectorOperations::clip (buffer.getWritePointer (c), buffer.getReadPointer (c), -ceilingGain, ceilingGain, n);
        const float after = buffer.getMagnitude (0, n);
        if (before > 1.0e-5f && after > 1.0e-5f)
            gr += juce::jmax (0.0f, juce::Decibels::gainToDecibels (before) - juce::Decibels::gainToDecibels (after));
    }

    loudness.process (buffer);
    lufs.store (loudness.getLufs());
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
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void MonarchProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* MonarchProcessor::createEditor() { return new MonarchEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MonarchProcessor(); }
