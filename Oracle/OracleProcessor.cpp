#include "OracleProcessor.h"
#include "OracleEditor.h"
#include "Dsp.h"

using APVTS = juce::AudioProcessorValueTreeState;
using Coefs = juce::dsp::IIR::Coefficients<float>;

namespace
{
float toLufs (double meanSquare) { return meanSquare > 1.0e-10 ? (float) (-0.691 + 10.0 * std::log10 (meanSquare)) : -100.0f; }
float ratioDb (float part, float whole) { return part > 1.0e-12f && whole > 1.0e-12f ? 10.0f * std::log10 (part / whole) : -100.0f; }
}

APVTS::ParameterLayout OracleProcessor::createLayout()
{
    APVTS::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "profile", 1 }, "Target", juce::StringArray { "-14", "-10", "-8" }, 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "speed", 1 }, "Speed", juce::StringArray { "SLOW", "MED", "FAST" }, 1));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "freeze", 1 }, "Freeze", false));
    return layout;
}

OracleProcessor::OracleProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ORACLE", createLayout())
{
}

bool OracleProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono()) && out == layouts.getMainInputChannelSet();
}

void OracleProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const float top = (float) sampleRate * 0.45f;
    for (int c = 0; c < 2; ++c)
    {
        kShelf[c].coefficients = monarch::kWeightingShelf (sampleRate);
        kHigh[c].coefficients = monarch::kWeightingHighpass (sampleRate);
        lowPass[c].coefficients = Coefs::makeLowPass (sampleRate, 120.0f, 0.707f);
    }
    bandLow.coefficients = Coefs::makeLowPass (sampleRate, 200.0f, 0.707f);
    bandHigh.coefficients = Coefs::makeHighPass (sampleRate, juce::jmin (top, 4000.0f), 0.707f);
    bandMidHp.coefficients = Coefs::makeHighPass (sampleRate, 200.0f, 0.707f);
    bandMidLp.coefficients = Coefs::makeLowPass (sampleRate, juce::jmin (top, 4000.0f), 0.707f);
    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR);
    oversampler->initProcessing ((size_t) samplesPerBlock);
    copy.setSize (2, samplesPerBlock);
    hopSize = juce::jmax (1, (int) std::round (sampleRate / 10.0));
    slow = std::exp (-1.0f / (1.0f * (float) sampleRate));
    fast = std::exp (-1.0f / (0.3f * (float) sampleRate));
    reset();
}

void OracleProcessor::reset()
{
    for (auto* f : { &kShelf[0], &kShelf[1], &kHigh[0], &kHigh[1], &lowPass[0], &lowPass[1], &bandLow, &bandHigh, &bandMidHp, &bandMidLp })
        f->reset();
    if (oversampler != nullptr)
        oversampler->reset(); // otherwise the tail of earlier audio shows up as a peak in the fresh reading
    hops.fill (0.0);
    histogram.fill (0);
    hopCount = hopPos = hopsSeen = hopsWithSignal = 0;
    hopSum = 0.0;
    corrLR = corrLL = corrRR = lowLR = lowLL = lowRR = dcMean = 0.0f;
    bandMs[0] = bandMs[1] = bandMs[2] = 0.0f;
    clipRun[0] = clipRun[1] = 0;
    for (auto* a : { &aMomentary, &aShort, &aIntegrated, &aTruePeak, &aTruePeakMax, &aLow, &aMid, &aHigh })
        a->store (-100.0f);
    aCorr.store (1.0f);
    aLowCorr.store (1.0f);
    aDc.store (0.0f);
    aSeconds.store (0.0f);
    aClips.store (0);
}

void OracleProcessor::finishHop()
{
    hops[(size_t) hopPos] = hopSum / (double) hopSize;
    hopPos = (hopPos + 1) % (int) hops.size();
    hopSum = 0.0;
    hopCount = 0;
    ++hopsSeen;

    auto meanOfLast = [this] (int count)
    {
        double sum = 0.0;
        const int n = juce::jmin (count, hopsSeen);
        for (int i = 1; i <= n; ++i)
            sum += hops[(size_t) ((hopPos - i + (int) hops.size()) % (int) hops.size())];
        return n > 0 ? sum / n : 0.0;
    };
    const float momentary = toLufs (meanOfLast (4));
    aMomentary.store (momentary);
    aShort.store (toLufs (meanOfLast (30)));

    // integrated: 400 ms blocks above -70 LUFS, then only those within 10 dB of their own average
    if (hopsSeen >= 4 && momentary > -70.0f)
    {
        ++histogram[(size_t) juce::jlimit (0, 999, (int) ((momentary + 70.0f) * 10.0f))];
        ++hopsWithSignal;
        aSeconds.store ((float) hopsWithSignal * 0.1f);
    }
    auto gatedMean = [this] (int firstBin, int& blocks)
    {
        double energy = 0.0;
        blocks = 0;
        for (int b = firstBin; b < 1000; ++b)
            if (histogram[(size_t) b] > 0)
            {
                energy += histogram[(size_t) b] * std::pow (10.0, (-70.0 + (b + 0.5) * 0.1 + 0.691) / 10.0);
                blocks += histogram[(size_t) b];
            }
        return blocks > 0 ? energy / blocks : 0.0;
    };
    int blocks = 0;
    const double ungated = gatedMean (0, blocks);
    if (blocks > 0)
    {
        const float relative = toLufs (ungated) - 10.0f;
        const double gated = gatedMean (juce::jlimit (0, 999, (int) ((relative + 70.0f) * 10.0f)), blocks);
        aIntegrated.store (blocks > 0 ? toLufs (gated) : toLufs (ungated));
    }
}

void OracleProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = buffer.getNumChannels();
    if (n == 0 || chans == 0)
        return;
    if (resetRequested.exchange (false))
        reset();

    const float* in[2] = { buffer.getReadPointer (0), buffer.getReadPointer (chans > 1 ? 1 : 0) };
    int clips = 0;
    for (int i = 0; i < n; ++i)
    {
        const float l = in[0][i], r = in[1][i];

        // loudness
        float weighted = 0.0f;
        for (int c = 0; c < juce::jmin (chans, 2); ++c)
        {
            const float y = kHigh[c].processSample (kShelf[c].processSample (in[c][i]));
            weighted += y * y;
        }
        hopSum += weighted;
        if (++hopCount >= hopSize)
            finishHop();

        // phase, whole signal and below 120 Hz
        corrLR = fast * corrLR + (1.0f - fast) * l * r;
        corrLL = fast * corrLL + (1.0f - fast) * l * l;
        corrRR = fast * corrRR + (1.0f - fast) * r * r;
        const float ll = lowPass[0].processSample (l), lr = lowPass[1].processSample (r);
        lowLR = fast * lowLR + (1.0f - fast) * ll * lr;
        lowLL = fast * lowLL + (1.0f - fast) * ll * ll;
        lowRR = fast * lowRR + (1.0f - fast) * lr * lr;

        // tonal balance and DC
        const float mono = 0.5f * (l + r);
        const float bands[3] = { bandLow.processSample (mono), bandMidLp.processSample (bandMidHp.processSample (mono)), bandHigh.processSample (mono) };
        for (int b = 0; b < 3; ++b)
            bandMs[b] = slow * bandMs[b] + (1.0f - slow) * bands[b] * bands[b];
        dcMean = slow * dcMean + (1.0f - slow) * mono;

        // clipping: three or more samples in a row pinned at full scale
        for (int c = 0; c < juce::jmin (chans, 2); ++c)
        {
            if (std::abs (in[c][i]) >= 0.9999f) { if (++clipRun[c] == 3) ++clips; }
            else clipRun[c] = 0;
        }

        fftFifo[fftIndex++] = mono;
        scopeFifo[0][scopeIndex] = l;
        scopeFifo[1][scopeIndex++] = r;
        if (fftIndex == fftSize || scopeIndex == scopeSize)
        {
            const juce::SpinLock::ScopedTryLockType tryLock (lock);
            if (fftIndex == fftSize)
            {
                fftIndex = 0;
                if (tryLock.isLocked()) { std::copy (std::begin (fftFifo), std::end (fftFifo), std::begin (fftReady)); fftBlockReady.store (true); }
            }
            if (scopeIndex == scopeSize)
            {
                scopeIndex = 0;
                if (tryLock.isLocked())
                {
                    for (int c = 0; c < 2; ++c)
                        std::copy (std::begin (scopeFifo[c]), std::end (scopeFifo[c]), std::begin (scopeReady[c]));
                    scopeBlockReady.store (true);
                }
            }
        }
    }
    if (! std::isfinite (hopSum) || ! std::isfinite (corrLL + corrRR + corrLR + lowLL + lowRR + lowLR + bandMs[0] + bandMs[1] + bandMs[2] + dcMean))
        reset(); // a non-finite input would otherwise poison the running averages for good

    if (clips > 0)
        aClips.fetch_add (clips);
    aCorr.store (corrLL * corrRR > 1.0e-14f ? corrLR / std::sqrt (corrLL * corrRR) : 1.0f);
    aLowCorr.store (lowLL * lowRR > 1.0e-14f ? lowLR / std::sqrt (lowLL * lowRR) : 1.0f);
    const float total = bandMs[0] + bandMs[1] + bandMs[2];
    aLow.store (ratioDb (bandMs[0], total));
    aMid.store (ratioDb (bandMs[1], total));
    aHigh.store (ratioDb (bandMs[2], total));
    aDc.store (dcMean);

    // true peak: 4x oversampled copy. The audio itself is never touched.
    if (oversampler != nullptr && n <= copy.getNumSamples())
    {
        for (int c = 0; c < 2; ++c)
            copy.copyFrom (c, 0, in[c], n);
        juce::dsp::AudioBlock<float> block (copy.getArrayOfWritePointers(), 2, (size_t) n);
        const auto up = oversampler->processSamplesUp (block);
        float peak = 0.0f;
        for (size_t c = 0; c < up.getNumChannels(); ++c)
        {
            const auto range = juce::FloatVectorOperations::findMinAndMax (up.getChannelPointer (c), (int) up.getNumSamples());
            peak = juce::jmax (peak, -range.getStart(), range.getEnd());
        }
        if (std::isfinite (peak))
        {
            const float tp = juce::Decibels::gainToDecibels (peak, -100.0f);
            aTruePeak.store (tp);
            if (tp > aTruePeakMax.load())
                aTruePeakMax.store (tp);
        }
        else
            oversampler->reset();
    }
}

oracle::Readings OracleProcessor::getReadings() const
{
    oracle::Readings r;
    r.momentary = aMomentary.load();   r.shortTerm = aShort.load();          r.integrated = aIntegrated.load();
    r.truePeak = aTruePeak.load();     r.truePeakMax = aTruePeakMax.load();
    r.correlation = aCorr.load();      r.lowCorrelation = aLowCorr.load();
    r.low = aLow.load();               r.mid = aMid.load();                  r.high = aHigh.load();
    r.dc = aDc.load();                 r.clips = aClips.load();              r.seconds = aSeconds.load();
    return r;
}

bool OracleProcessor::pullSpectrumBlock (float* dest)
{
    if (! fftBlockReady.load())
        return false;
    const juce::SpinLock::ScopedLockType scoped (lock);
    std::copy (std::begin (fftReady), std::end (fftReady), dest);
    fftBlockReady.store (false);
    return true;
}

bool OracleProcessor::pullScopeBlock (float* left, float* right)
{
    if (! scopeBlockReady.load())
        return false;
    const juce::SpinLock::ScopedLockType scoped (lock);
    std::copy (std::begin (scopeReady[0]), std::end (scopeReady[0]), left);
    std::copy (std::begin (scopeReady[1]), std::end (scopeReady[1]), right);
    scopeBlockReady.store (false);
    return true;
}

void OracleProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void OracleProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            for (auto* param : getParameters())
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
                    ranged->setValueNotifyingHost (ranged->convertTo0to1 (apvts.getRawParameterValue (ranged->getParameterID())->load()));
        }
}

juce::AudioProcessorEditor* OracleProcessor::createEditor() { return new OracleEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OracleProcessor(); }
