#pragma once
#include <juce_dsp/juce_dsp.h>

// Small DSP building blocks used by the Monarch chain. Header-only so the chain reads top to bottom
// in PluginProcessor.cpp.
namespace monarch
{
/** Stereo-linked feed-forward compressor that reports its gain reduction. */
struct GlueCompressor
{
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        env = 0.0f;
        setTimes (30.0f, 220.0f);
    }

    void setTimes (float attackMs, float releaseMs)
    {
        atk = std::exp (-1.0f / (0.001f * attackMs * (float) sr));
        rel = std::exp (-1.0f / (0.001f * releaseMs * (float) sr));
    }

    /** Returns the largest gain reduction (in dB, >= 0) applied during the block. */
    float process (juce::AudioBuffer<float>& buf, float thresholdDb, float ratio, float makeupDb)
    {
        const int n = buf.getNumSamples();
        const int chans = buf.getNumChannels();
        const float makeup = juce::Decibels::decibelsToGain (makeupDb);
        const float slope = 1.0f - 1.0f / juce::jmax (1.0f, ratio);
        float maxGr = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            float peak = 0.0f;
            for (int c = 0; c < chans; ++c)
                peak = juce::jmax (peak, std::abs (buf.getSample (c, i)));

            env = peak > env ? atk * env + (1.0f - atk) * peak
                             : rel * env + (1.0f - rel) * peak;

            const float over = juce::Decibels::gainToDecibels (env, -100.0f) - thresholdDb;
            const float grDb = over > 0.0f ? over * slope : 0.0f;
            maxGr = juce::jmax (maxGr, grDb);
            const float g = juce::Decibels::decibelsToGain (-grDb) * makeup;

            for (int c = 0; c < chans; ++c)
                buf.setSample (c, i, buf.getSample (c, i) * g);
        }
        return maxGr;
    }

    double sr = 44100.0;
    float env = 0.0f, atk = 0.0f, rel = 0.0f;
};

/** Loudness estimate: K-weighting (ITU-R BS.1770 filter shapes) and a 1 s exponential integrator.
    Reads close to short-term LUFS, without the standard's gating. */
struct LoudnessMeter
{
    void prepare (double sampleRate, int channels)
    {
        using Coefs = juce::dsp::IIR::Coefficients<float>;
        shelf.clear();
        highpass.clear();
        for (int c = 0; c < channels; ++c)
        {
            shelf.emplace_back (Coefs::makeHighShelf (sampleRate, 1500.0f, 0.707f, juce::Decibels::decibelsToGain (4.0f)));
            highpass.emplace_back (Coefs::makeHighPass (sampleRate, 38.0f, 0.5f));
        }
        coef = std::exp (-1.0f / (1.0f * (float) sampleRate));
        meanSquare = 0.0f;
    }

    void process (const juce::AudioBuffer<float>& buf)
    {
        const int n = buf.getNumSamples();
        const int chans = juce::jmin (buf.getNumChannels(), (int) shelf.size());
        for (int i = 0; i < n; ++i)
        {
            float sum = 0.0f;
            for (int c = 0; c < chans; ++c)
            {
                const float y = highpass[(size_t) c].processSample (shelf[(size_t) c].processSample (buf.getSample (c, i)));
                sum += y * y;
            }
            meanSquare = coef * meanSquare + (1.0f - coef) * sum;
        }
        if (! std::isfinite (meanSquare))
            meanSquare = 0.0f;
    }

    float getLufs() const
    {
        return meanSquare > 1.0e-10f ? -0.691f + 10.0f * std::log10 (meanSquare) : -100.0f;
    }

    std::vector<juce::dsp::IIR::Filter<float>> shelf, highpass;
    float coef = 0.0f, meanSquare = 0.0f;
};
} // namespace monarch
