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

/** Look-ahead brickwall limiter. The audio is delayed by the look-ahead time so the gain is already
    down when a peak arrives: output never exceeds the ceiling and transients are not clipped.
    Adds no gain of its own. */
struct BrickwallLimiter
{
    void prepare (double sampleRate, int channels)
    {
        lookahead = juce::jmax (8, (int) (0.002 * sampleRate));
        delay.setSize (channels, lookahead);
        delay.clear();
        needed.assign ((size_t) lookahead + 1, 1.0f);
        minima.assign ((size_t) lookahead, 1.0f);
        pos = minPos = neededPos = 0;
        minSum = (float) lookahead;
        held = 1.0f;
        sr = sampleRate;
        setRelease (120.0f);
    }

    void setRelease (float ms) { release = std::exp (-1.0f / (0.001f * ms * (float) sr)); }

    int getLatency() const { return lookahead; }

    /** Returns the largest gain reduction (dB, >= 0) applied during the block. */
    float process (juce::AudioBuffer<float>& buf, float ceilingDb)
    {
        const float ceiling = juce::Decibels::decibelsToGain (ceilingDb);
        const int chans = juce::jmin (buf.getNumChannels(), delay.getNumChannels());
        float lowest = 1.0f;

        for (int i = 0; i < buf.getNumSamples(); ++i)
        {
            float peak = 0.0f;
            for (int c = 0; c < chans; ++c)
                peak = juce::jmax (peak, std::abs (buf.getSample (c, i)));

            // gain this sample needs, with a smooth release back to 1
            const float want = peak > ceiling ? ceiling / peak : 1.0f;
            held = juce::jmin (want, release * held + (1.0f - release));
            needed[(size_t) neededPos] = held;
            neededPos = (neededPos + 1) % (int) needed.size();

            // lowest needed gain across the look-ahead window, then averaged so the gain moves as a ramp
            float windowMin = 1.0f;
            for (float v : needed)
                windowMin = juce::jmin (windowMin, v);
            minSum += windowMin - minima[(size_t) minPos];
            minima[(size_t) minPos] = windowMin;
            minPos = (minPos + 1) % lookahead;
            const float gain = juce::jlimit (0.0f, 1.0f, minSum / (float) lookahead);
            lowest = juce::jmin (lowest, gain);

            for (int c = 0; c < chans; ++c)
            {
                const float delayed = delay.getSample (c, pos);
                delay.setSample (c, pos, buf.getSample (c, i));
                buf.setSample (c, i, delayed * gain);
            }
            pos = (pos + 1) % lookahead;
        }
        // keep the running sum from drifting
        minSum = 0.0f;
        for (float v : minima) minSum += v;
        return -juce::Decibels::gainToDecibels (lowest, -100.0f);
    }

    juce::AudioBuffer<float> delay;
    std::vector<float> needed, minima;
    int lookahead = 96, pos = 0, minPos = 0, neededPos = 0;
    float minSum = 96.0f, held = 1.0f, release = 0.0f;
    double sr = 44100.0;
};

/** The two K-weighting filters of ITU-R BS.1770, for any sample rate. Built from the analogue prototype
    published by De Man (2014); at 48 kHz this reproduces the standard's own coefficients. */
inline juce::dsp::IIR::Coefficients<float>::Ptr kWeightingShelf (double sampleRate)
{
    const double k = std::tan (juce::MathConstants<double>::pi * 1681.974450955533 / sampleRate), q = 0.7071752369554196;
    const double vh = std::pow (10.0, 3.999843853973347 / 20.0), vb = std::pow (vh, 0.4996667741545416);
    const double a0 = 1.0 + k / q + k * k;
    return new juce::dsp::IIR::Coefficients<float> ((float) ((vh + vb * k / q + k * k) / a0), (float) (2.0 * (k * k - vh) / a0),
                                                    (float) ((vh - vb * k / q + k * k) / a0), 1.0f,
                                                    (float) (2.0 * (k * k - 1.0) / a0), (float) ((1.0 - k / q + k * k) / a0));
}

inline juce::dsp::IIR::Coefficients<float>::Ptr kWeightingHighpass (double sampleRate)
{
    const double k = std::tan (juce::MathConstants<double>::pi * 38.13547087602444 / sampleRate), q = 0.5003270373238773;
    const double a0 = 1.0 + k / q + k * k;
    return new juce::dsp::IIR::Coefficients<float> (1.0f, -2.0f, 1.0f, 1.0f, (float) (2.0 * (k * k - 1.0) / a0), (float) ((1.0 - k / q + k * k) / a0));
}

/** Loudness estimate: K-weighting (ITU-R BS.1770 filter shapes) and a 1 s exponential integrator.
    Reads close to short-term LUFS, without the standard's gating. */
struct LoudnessMeter
{
    void prepare (double sampleRate, int channels)
    {
        shelf.clear();
        highpass.clear();
        for (int c = 0; c < channels; ++c)
        {
            shelf.emplace_back (kWeightingShelf (sampleRate));
            highpass.emplace_back (kWeightingHighpass (sampleRate));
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
