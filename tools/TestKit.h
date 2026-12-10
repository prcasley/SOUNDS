#pragma once
// Tiny test helpers shared by the Monarch and Specter stress tests.
#include <juce_audio_utils/juce_audio_utils.h>

namespace testkit
{
inline int passed = 0, failed = 0;

inline void check (bool ok, const juce::String& what)
{
    ok ? ++passed : ++failed;
    if (! ok)
        std::printf ("  FAIL  %s\n", what.toRawUTF8());
}

inline void section (const char* name) { std::printf ("%s\n", name); }

inline int finish()
{
    std::printf ("\n%d checks passed, %d failed\n%s\n", passed, failed, failed == 0 ? "PASS" : "FAIL");
    return failed == 0 ? 0 : 1;
}

inline bool isFinite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i)))
                return false;
    return true;
}

inline float peak (const juce::AudioBuffer<float>& b) { return b.getMagnitude (0, b.getNumSamples()); }

inline float rmsDb (const juce::AudioBuffer<float>& b, int channel, int start, int num)
{
    return juce::Decibels::gainToDecibels (b.getRMSLevel (channel, start, num), -160.0f);
}

inline void setParam (juce::AudioProcessorValueTreeState& s, const char* id, float value)
{
    auto* p = s.getParameter (id);
    jassert (p != nullptr);
    p->setValueNotifyingHost (p->convertTo0to1 (value));
}

inline void randomise (juce::AudioProcessor& proc, juce::Random& rng)
{
    for (auto* p : proc.getParameters())
    {
        float v = rng.nextFloat();
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p)) // land on a position the control can really take
            v = ranged->convertTo0to1 (ranged->convertFrom0to1 (v));
        p->setValueNotifyingHost (v);
    }
}

/** Runs `input` through the processor in blocks of `block` samples and returns the output. */
inline juce::AudioBuffer<float> run (juce::AudioProcessor& proc, const juce::AudioBuffer<float>& input, int block,
                                     const std::function<void (int, int, juce::MidiBuffer&)>& midiFor = nullptr)
{
    juce::AudioBuffer<float> out;
    out.makeCopyOf (input);
    for (int pos = 0; pos < out.getNumSamples(); pos += block)
    {
        const int n = juce::jmin (block, out.getNumSamples() - pos);
        juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), out.getNumChannels(), pos, n);
        juce::MidiBuffer midi;
        if (midiFor != nullptr)
            midiFor (pos, n, midi);
        proc.processBlock (view, midi);
    }
    return out;
}

inline juce::AudioBuffer<float> tone (double sr, double seconds, float hz, float gain, int channels = 2, bool invertRight = false)
{
    juce::AudioBuffer<float> b (channels, (int) (sr * seconds));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float v = gain * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / sr);
        for (int c = 0; c < channels; ++c)
            b.setSample (c, i, c == 1 && invertRight ? -v : v);
    }
    return b;
}

inline juce::AudioBuffer<float> noise (double sr, double seconds, float gain, juce::Random& rng, int channels = 2)
{
    juce::AudioBuffer<float> b (channels, (int) (sr * seconds));
    for (int c = 0; c < channels; ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.setSample (c, i, gain * (rng.nextFloat() * 2.0f - 1.0f));
    return b;
}
} // namespace testkit
