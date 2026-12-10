#include "WardenProcessor.h"
#include "WardenEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

namespace
{
constexpr float ratios[] = { 2.0f, 4.0f, 8.0f, 20.0f };
}

APVTS::ParameterLayout WardenProcessor::createLayout()
{
    using Range = juce::NormalisableRange<float>;
    APVTS::ParameterLayout layout;
    auto f = [&layout] (const char* id, const char* name, Range range, float def)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range, def));
    };
    auto skewed = [] (float lo, float hi, float centre, float step = 1.0f) { Range r (lo, hi, step); r.setSkewForCentre (centre); return r; };

    f ("gate", "Gate Threshold", Range (-80.0f, 0.0f, 0.5f), -80.0f);
    f ("hpf", "Low Cut", skewed (20.0f, 400.0f, 90.0f), 20.0f);
    f ("lowgain", "Low Gain", Range (-12.0f, 12.0f, 0.1f), 0.0f);
    f ("lowfreq", "Low Frequency", skewed (40.0f, 400.0f, 120.0f), 100.0f);
    f ("midgain", "Mid Gain", Range (-12.0f, 12.0f, 0.1f), 0.0f);
    f ("midfreq", "Mid Frequency", skewed (200.0f, 8000.0f, 1200.0f), 1000.0f);
    f ("midq", "Mid Q", skewed (0.3f, 6.0f, 1.2f, 0.1f), 1.0f);
    f ("highgain", "High Gain", Range (-12.0f, 12.0f, 0.1f), 0.0f);
    f ("highfreq", "High Frequency", skewed (2000.0f, 16000.0f, 6000.0f), 8000.0f);
    f ("thresh", "Compressor Threshold", Range (-40.0f, 0.0f, 0.5f), 0.0f);
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "ratio", 1 }, "Ratio", juce::StringArray { "2:1", "4:1", "8:1", "20:1" }, 1));
    f ("catk", "Compressor Attack", skewed (0.1f, 100.0f, 10.0f, 0.1f), 10.0f);
    f ("crel", "Compressor Release", skewed (20.0f, 1000.0f, 150.0f), 120.0f);
    f ("makeup", "Makeup Gain", Range (0.0f, 18.0f, 0.1f), 0.0f);
    f ("deess", "De-ess", Range (0.0f, 100.0f, 1.0f), 0.0f);
    f ("drive", "Drive", Range (0.0f, 100.0f, 1.0f), 0.0f);
    f ("pan", "Pan", Range (-100.0f, 100.0f, 1.0f), 0.0f);
    f ("out", "Output", Range (-24.0f, 12.0f, 0.1f), 0.0f);
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false));
    return layout;
}

WardenProcessor::WardenProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "WARDEN", createLayout())
{
}

bool WardenProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono()) && out == layouts.getMainInputChannelSet();
}

void WardenProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= warden::numPresets)
        return;
    currentPreset = index;
    for (size_t i = 0; i < std::size (warden::wardenParamIds); ++i)
        if (auto* param = apvts.getParameter (warden::wardenParamIds[i]))
            param->setValueNotifyingHost (param->convertTo0to1 (warden::presets[index].values[i]));
}

const juce::String WardenProcessor::getProgramName (int index)
{
    return index >= 0 && index < warden::numPresets ? warden::presets[index].name : "";
}

WardenProcessor::Coefs::Ptr WardenProcessor::makeStage (int stage, double rate) const
{
    auto gain = [] (float db) { return juce::Decibels::decibelsToGain (db); };
    const float top = (float) rate * 0.45f;
    switch (stage)
    {
        case 0:  return Coefs::makeHighPass (rate, juce::jmin (top, get ("hpf")), 0.707f);
        case 1:  return Coefs::makeLowShelf (rate, juce::jmin (top, get ("lowfreq")), 0.707f, gain (get ("lowgain")));
        case 2:  return Coefs::makePeakFilter (rate, juce::jmin (top, get ("midfreq")), get ("midq"), gain (get ("midgain")));
        default: return Coefs::makeHighShelf (rate, juce::jmin (top, get ("highfreq")), 0.707f, gain (get ("highgain")));
    }
}

void WardenProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) juce::jmax (1, getTotalNumOutputChannels()) };
    for (int i = 0; i < 4; ++i)
    {
        stages[i].prepare (spec);
        *stages[i].state = *makeStage (i, sr);
        lastStage[i][0] = -1.0e9f; // force a refresh on the first block
    }
    comp.prepare (sampleRate);
    gateEnv = essEnv = 0.0f;
    gateGain = 1.0f;
    essLow[0] = essLow[1] = essLow2[0] = essLow2[1] = 0.0f;
    for (auto* v : { &outGain, &panL, &panR, &driveMix })
        v->reset (sampleRate, 0.03);
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (get ("out")));
    const float angle = (get ("pan") * 0.01f + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
    panL.setCurrentAndTargetValue (std::cos (angle) * 1.41421356f);
    panR.setCurrentAndTargetValue (std::sin (angle) * 1.41421356f);
    driveMix.setCurrentAndTargetValue (get ("drive") * 0.01f);
}

void WardenProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = buffer.getNumChannels();
    if (n == 0 || chans == 0)
        return;
    for (int c = 0; c < 2; ++c)
        inPeak[c].store (buffer.getMagnitude (juce::jmin (c, chans - 1), 0, n));

    float compGr = 0.0f, gateGr = 0.0f, essGr = 0.0f;
    if (get ("bypass") < 0.5f)
    {
        // GATE: below the threshold the track is turned down by up to 40 dB. -80 is off.
        const float gateDb = get ("gate");
        if (gateDb > -79.5f)
        {
            const float threshold = juce::Decibels::decibelsToGain (gateDb);
            const float envRel = std::exp (-1.0f / (0.05f * (float) sr));
            const float open = 1.0f - std::exp (-1.0f / (0.001f * (float) sr)), close = 1.0f - std::exp (-1.0f / (0.12f * (float) sr));
            float lowest = 1.0f;
            for (int i = 0; i < n; ++i)
            {
                float peak = 0.0f;
                for (int c = 0; c < chans; ++c)
                    peak = juce::jmax (peak, std::abs (buffer.getSample (c, i)));
                gateEnv = juce::jmax (peak, gateEnv * envRel);
                const float target = gateEnv >= threshold ? 1.0f : 0.01f;
                gateGain += (target - gateGain) * (target > gateGain ? open : close);
                lowest = juce::jmin (lowest, gateGain);
                for (int c = 0; c < chans; ++c)
                    buffer.setSample (c, i, buffer.getSample (c, i) * gateGain);
            }
            gateGr = -juce::Decibels::gainToDecibels (lowest, -60.0f);
        }

        // EQ: refresh a stage only when one of its controls moved
        const float now[4][3] = { { get ("hpf"), 0.0f, 0.0f }, { get ("lowfreq"), get ("lowgain"), 0.0f },
                                  { get ("midfreq"), get ("midgain"), get ("midq") }, { get ("highfreq"), get ("highgain"), 0.0f } };
        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        for (int s = 0; s < 4; ++s)
        {
            if (now[s][0] != lastStage[s][0] || now[s][1] != lastStage[s][1] || now[s][2] != lastStage[s][2])
            {
                std::copy (std::begin (now[s]), std::end (now[s]), std::begin (lastStage[s]));
                *stages[s].state = *makeStage (s, sr);
            }
            if (s > 0 || lowCutActive())
                stages[s].process (ctx);
        }

        // COMPRESSOR
        comp.setTimes (get ("catk"), get ("crel"));
        compGr = comp.process (buffer, get ("thresh"), ratios[(int) get ("ratio")], get ("makeup"));

        // DE-ESSER: split at about 5 kHz and turn the top down while it is loud
        const float amount = get ("deess") * 0.01f;
        if (amount > 0.005f)
        {
            const float split = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * juce::jmin (5000.0f, (float) sr * 0.4f) / (float) sr);
            const float atk = std::exp (-1.0f / (0.001f * (float) sr)), rel = std::exp (-1.0f / (0.06f * (float) sr));
            const float thresholdDb = -24.0f - 16.0f * amount;
            for (int i = 0; i < n; ++i)
            {
                float highs[2] {}, loudest = 0.0f;
                for (int c = 0; c < chans && c < 2; ++c)
                {
                    const float x = buffer.getSample (c, i);
                    essLow[c] += split * (x - essLow[c]);          // two stages, so the split is steep enough
                    essLow2[c] += split * (essLow[c] - essLow2[c]); // that the cut really removes the highs
                    highs[c] = x - essLow2[c];
                    loudest = juce::jmax (loudest, std::abs (highs[c]));
                }
                essEnv = loudest > essEnv ? atk * essEnv + (1.0f - atk) * loudest : rel * essEnv + (1.0f - rel) * loudest;
                const float over = juce::Decibels::gainToDecibels (essEnv, -100.0f) - thresholdDb;
                const float cutDb = over > 0.0f ? juce::jmin (12.0f * amount, over * 0.75f) : 0.0f;
                essGr = juce::jmax (essGr, cutDb);
                const float g = juce::Decibels::decibelsToGain (-cutDb);
                for (int c = 0; c < chans && c < 2; ++c)
                    buffer.setSample (c, i, essLow2[c] + highs[c] * g);
            }
        }

        // DRIVE, PAN and OUTPUT
        driveMix.setTargetValue (get ("drive") * 0.01f);
        outGain.setTargetValue (juce::Decibels::decibelsToGain (get ("out")));
        const float angle = (get ("pan") * 0.01f + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        panL.setTargetValue (std::cos (angle) * 1.41421356f); // 1.0 each side at centre
        panR.setTargetValue (std::sin (angle) * 1.41421356f);
        constexpr float k = 2.0f;
        const float norm = 1.0f / std::tanh (k);
        for (int i = 0; i < n; ++i)
        {
            const float mix = driveMix.getNextValue(), gain = outGain.getNextValue(), l = panL.getNextValue(), r = panR.getNextValue();
            for (int c = 0; c < chans; ++c)
            {
                float x = buffer.getSample (c, i);
                x += mix * (std::tanh (k * x) * norm - x);
                buffer.setSample (c, i, x * gain * (chans > 1 ? (c == 0 ? l : r) : 1.0f));
            }
        }
    }

    compReductionDb.store (compGr);
    gateReductionDb.store (gateGr);
    deessReductionDb.store (essGr);
    for (int c = 0; c < 2; ++c)
        outPeak[c].store (buffer.getMagnitude (juce::jmin (c, chans - 1), 0, n));

    const auto* l = buffer.getReadPointer (0);
    const auto* r = buffer.getReadPointer (chans > 1 ? 1 : 0);
    for (int i = 0; i < n; ++i)
    {
        fifo[fifoIndex++] = 0.5f * (l[i] + r[i]);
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
}

bool WardenProcessor::pullSpectrumBlock (float* dest)
{
    if (! blockReady.load())
        return false;
    const juce::SpinLock::ScopedLockType lock (spectrumLock);
    std::copy (std::begin (ready), std::end (ready), dest);
    blockReady.store (false);
    return true;
}

void WardenProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void WardenProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            currentPreset = juce::jlimit (0, warden::numPresets - 1, (int) state.getProperty ("preset", 0));
            apvts.replaceState (state);
            // push every restored value back through its parameter, so a stray in-between value cannot survive
            for (auto* param : getParameters())
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
                    ranged->setValueNotifyingHost (ranged->convertTo0to1 (apvts.getRawParameterValue (ranged->getParameterID())->load()));
        }
}

juce::AudioProcessorEditor* WardenProcessor::createEditor() { return new WardenEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new WardenProcessor(); }
