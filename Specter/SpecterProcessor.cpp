#include "SpecterProcessor.h"
#include "SpecterEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

namespace
{
constexpr float twoPi = juce::MathConstants<float>::twoPi;
constexpr int unisonCounts[] = { 1, 3, 5, 7 };

/** Band-limited step correction (PolyBLEP) to tame aliasing on saw and square edges. */
float polyBlep (float t, float dt)
{
    if (t < dt)        { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

float oscillator (int wave, float phase, float dt)
{
    phase -= std::floor (phase);
    switch (wave)
    {
        case 1:  return 2.0f * phase - 1.0f - polyBlep (phase, dt);
        case 2:  { float half = phase + 0.5f; half -= std::floor (half);
                   return (phase < 0.5f ? 1.0f : -1.0f) + polyBlep (phase, dt) - polyBlep (half, dt); }
        case 3:  return 4.0f * std::abs (phase - 0.5f) - 1.0f;
        default: return std::sin (twoPi * phase);
    }
}

struct SpecterSound : juce::SynthesiserSound
{
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

class SpecterVoice : public juce::SynthesiserVoice
{
public:
    explicit SpecterVoice (const SpecterSettings& s) : settings (s) {}

    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<SpecterSound*> (s) != nullptr; }

    void setCurrentPlaybackSampleRate (double rate) override
    {
        SynthesiserVoice::setCurrentPlaybackSampleRate (rate);
        if (rate > 0.0)
        {
            ampEnv.setSampleRate (rate);
            filterEnv.setSampleRate (rate);
            filter.prepare ({ rate, 512, 2 });
        }
    }

    void startNote (int note, float velocity, juce::SynthesiserSound*, int pitchWheel) override
    {
        pitchWheelMoved (pitchWheel); // the wheel may already be off-centre when the note starts
        glideTo (note);
        frequency = targetFrequency;
        level = 0.35f + 0.65f * velocity;
        for (int u = 0; u < 7; ++u)
            phase[u] = random.nextFloat();
        phase2 = subPhase = 0.0f;
        filter.reset();
        ampEnv.setParameters (settings.amp);
        filterEnv.setParameters (settings.filter);
        ampEnv.noteOn();
        filterEnv.noteOn();
    }

    /** Mono mode: slide to a new note without restarting the envelopes. */
    void glideTo (int note)
    {
        targetFrequency = (float) juce::MidiMessage::getMidiNoteInHertz (note);
        keyTrack = std::pow (2.0f, ((float) note - 60.0f) / 12.0f * 0.3f);
    }

    void stopNote (float, bool allowTailOff) override
    {
        if (allowTailOff)
        {
            ampEnv.noteOff();
            filterEnv.noteOff();
        }
        else
        {
            ampEnv.reset();
            clearCurrentNote();
        }
    }

    void pitchWheelMoved (int value) override { bend = std::pow (2.0f, ((float) value - 8192.0f) / 8192.0f * 2.0f / 12.0f); }
    void controllerMoved (int, int) override {}

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int num) override
    {
        if (! ampEnv.isActive())
            return;
        const auto& s = settings;
        const float rate = (float) getSampleRate();
        const float glide = s.glideSeconds > 0.001f ? std::exp (-1.0f / (s.glideSeconds * rate)) : 0.0f;
        const float lfoStep = s.lfoRate / rate;
        const int voices = s.unison;
        const float norm = 1.0f / std::sqrt ((float) voices);
        ampEnv.setParameters (s.amp);
        filterEnv.setParameters (s.filter);
        filter.setType (s.filterType == 1 ? juce::dsp::StateVariableTPTFilterType::bandpass
                      : s.filterType == 2 ? juce::dsp::StateVariableTPTFilterType::highpass
                                          : juce::dsp::StateVariableTPTFilterType::lowpass);
        filter.setResonance (0.707f + s.reso * 7.0f);

        for (int i = 0; i < num; ++i)
        {
            frequency = glide * frequency + (1.0f - glide) * targetFrequency;
            lfoPhase += lfoStep;
            lfoPhase -= std::floor (lfoPhase);
            const float lfo = std::sin (twoPi * lfoPhase);
            const float vibrato = s.lfoDest == 1 ? std::pow (2.0f, lfo * s.lfoDepth * 0.5f / 12.0f) : 1.0f;
            const float f = frequency * bend * vibrato;
            const float dt = f / rate;

            const float dt2 = dt * s.osc2Ratio;
            const float osc2 = oscillator (s.osc2Wave, phase2, dt2);
            phase2 += dt2;
            phase2 -= std::floor (phase2);

            float left = 0.0f, right = 0.0f;
            for (int u = 0; u < voices; ++u)
            {
                const float spread = voices > 1 ? (float) u / (float) (voices - 1) * 2.0f - 1.0f : 0.0f; // -1..1
                const float udt = dt * (1.0f + spread * s.detune * 0.012f);
                const float v = oscillator (s.osc1Wave, phase[u] + s.fm * 0.6f * osc2, s.fm > 0.001f ? 0.0f : udt);
                phase[u] += udt;
                phase[u] -= std::floor (phase[u]);
                left += v * (1.0f - 0.5f * spread);
                right += v * (1.0f + 0.5f * spread);
            }
            subPhase += dt * 0.5f;
            subPhase -= std::floor (subPhase);
            const float common = s.oscMix * osc2 + s.sub * std::sin (twoPi * subPhase) + s.noise * 0.5f * (random.nextFloat() * 2.0f - 1.0f);
            left = left * norm * (1.0f - s.oscMix) + common;
            right = right * norm * (1.0f - s.oscMix) + common;

            const float fenv = filterEnv.getNextSample();
            if ((i & 15) == 0) // control rate
            {
                const float mod = s.envAmt * fenv * 7.0f + (s.lfoDest == 2 ? lfo * s.lfoDepth * 2.0f : 0.0f);
                filter.setCutoffFrequency (juce::jlimit (20.0f, juce::jmin (18000.0f, rate * 0.45f), s.cutoff * keyTrack * std::pow (2.0f, mod)));
            }
            const float amp = ampEnv.getNextSample() * level * 0.5f;
            out.addSample (0, start + i, filter.processSample (0, left) * amp);
            if (out.getNumChannels() > 1)
                out.addSample (1, start + i, filter.processSample (1, right) * amp);
        }
        if (! ampEnv.isActive())
            clearCurrentNote();
    }

private:
    const SpecterSettings& settings;
    juce::ADSR ampEnv, filterEnv;
    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::Random random;
    float phase[7] {}, phase2 = 0.0f, subPhase = 0.0f, lfoPhase = 0.0f;
    float frequency = 440.0f, targetFrequency = 440.0f, keyTrack = 1.0f, bend = 1.0f, level = 1.0f;
};

/** Adds mono/legato behaviour: in mono mode a new note slides the sounding voice instead of starting another. */
class SpecterSynth : public juce::Synthesiser
{
public:
    explicit SpecterSynth (const SpecterSettings& s) : settings (s) {}

    void noteOn (int channel, int note, float velocity) override
    {
        if (settings.mono)
        {
            const juce::ScopedLock lock (this->lock);
            for (auto* v : voices)
                if (v->isVoiceActive() && v->isKeyDown())
                {
                    static_cast<SpecterVoice*> (v)->glideTo (note);
                    heldNote = note;
                    return;
                }
            for (auto* v : voices)
                if (v->isVoiceActive())
                    v->stopNote (0.0f, false);
            heldNote = note;
        }
        Synthesiser::noteOn (channel, note, velocity);
    }

    void noteOff (int channel, int note, float velocity, bool allowTailOff) override
    {
        if (settings.mono)
        {
            if (note != heldNote)
                return;
            const juce::ScopedLock lock (this->lock);
            for (auto* v : voices)
                if (v->isVoiceActive())
                    v->stopNote (velocity, allowTailOff), v->setKeyDown (false);
            return;
        }
        Synthesiser::noteOff (channel, note, velocity, allowTailOff);
    }

private:
    const SpecterSettings& settings;
    int heldNote = -1;
};
} // namespace

APVTS::ParameterLayout SpecterProcessor::createLayout()
{
    using Float = juce::AudioParameterFloat;
    using Range = juce::NormalisableRange<float>;
    APVTS::ParameterLayout layout;
    auto f = [&layout] (const char* id, const char* name, Range range, float def)
    {
        layout.add (std::make_unique<Float> (juce::ParameterID { id, 1 }, name, range, def));
    };
    auto c = [&layout] (const char* id, const char* name, juce::StringArray items, int def)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    };
    auto time = [] (float max) { Range r (0.001f, max, 0.001f); r.setSkewForCentre (max * 0.12f); return r; };
    Range cutoff (20.0f, 18000.0f, 1.0f);
    cutoff.setSkewForCentre (900.0f);
    const juce::StringArray waves { "SINE", "SAW", "SQR", "TRI" };

    c ("osc1wave", "Osc 1 Wave", waves, 1);        c ("osc2wave", "Osc 2 Wave", waves, 1);
    f ("osc2semi", "Osc 2 Semitones", Range (-24.0f, 24.0f, 1.0f), 0.0f);
    f ("osc2fine", "Osc 2 Fine", Range (-50.0f, 50.0f, 1.0f), 0.0f);
    f ("oscmix", "Osc Mix", Range (0.0f, 100.0f, 1.0f), 50.0f);
    f ("fm", "FM", Range (0.0f, 100.0f, 1.0f), 0.0f);
    c ("unison", "Unison", { "1", "3", "5", "7" }, 0);
    f ("detune", "Detune", Range (0.0f, 100.0f, 1.0f), 20.0f);
    f ("sub", "Sub", Range (0.0f, 100.0f, 1.0f), 0.0f);
    f ("noise", "Noise", Range (0.0f, 100.0f, 1.0f), 0.0f);
    f ("cutoff", "Cutoff", cutoff, 2000.0f);
    f ("reso", "Resonance", Range (0.0f, 100.0f, 1.0f), 10.0f);
    f ("envamt", "Filter Envelope", Range (-100.0f, 100.0f, 1.0f), 0.0f);
    c ("ftype", "Filter Type", { "LP", "BP", "HP" }, 0);
    f ("fatk", "Filter Attack", time (5.0f), 0.01f);  f ("fdec", "Filter Decay", time (5.0f), 0.3f);
    f ("attack", "Attack", time (5.0f), 0.005f);      f ("decay", "Decay", time (5.0f), 0.3f);
    f ("sustain", "Sustain", Range (0.0f, 100.0f, 1.0f), 80.0f);
    f ("release", "Release", time (8.0f), 0.3f);
    f ("lforate", "LFO Rate", Range (0.1f, 20.0f, 0.1f), 5.0f);
    f ("lfodepth", "LFO Depth", Range (0.0f, 100.0f, 1.0f), 0.0f);
    c ("lfodest", "LFO Target", { "OFF", "PITCH", "FILTER" }, 0);
    f ("glide", "Glide", Range (0.0f, 500.0f, 1.0f), 0.0f);
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "mono", 1 }, "Mono", false));
    f ("drive", "Drive", Range (0.0f, 100.0f, 1.0f), 0.0f);    f ("chorus", "Chorus", Range (0.0f, 100.0f, 1.0f), 0.0f);
    f ("delay", "Delay", Range (0.0f, 100.0f, 1.0f), 0.0f);    f ("reverb", "Reverb", Range (0.0f, 100.0f, 1.0f), 0.0f);
    f ("level", "Level", Range (-24.0f, 6.0f, 0.1f), -8.0f);
    return layout;
}

SpecterProcessor::SpecterProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SPECTER", createLayout())
{
    auto* s = new SpecterSynth (settings);
    for (int i = 0; i < 16; ++i)
        s->addVoice (new SpecterVoice (settings));
    s->addSound (new SpecterSound());
    synthOwner.reset (s);
    setCurrentProgram (0);
}

bool SpecterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void SpecterProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= specter::numPresets)
        return;
    currentPreset = index;
    const auto& preset = specter::presets[index];
    for (size_t i = 0; i < std::size (specter::specterParamIds); ++i)
        if (auto* param = apvts.getParameter (specter::specterParamIds[i]))
            param->setValueNotifyingHost (param->convertTo0to1 (preset.values[i]));
}

const juce::String SpecterProcessor::getProgramName (int index)
{
    return index >= 0 && index < specter::numPresets ? specter::presets[index].name : "";
}

void SpecterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxBlock = juce::jmax (1, samplesPerBlock);
    synthOwner->setCurrentPlaybackSampleRate (sampleRate);
    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    chorus.prepare (spec);
    chorus.setRate (0.7f);
    chorus.setDepth (0.25f);
    chorus.setCentreDelay (9.0f);
    chorus.setFeedback (0.0f);
    reverb.prepare (spec);
    delayBuffer.setSize (2, (int) (sampleRate * 0.36));
    delayBuffer.clear();
    delayPos = 0;
    limiter.prepare (sampleRate, 2);
    level.reset (sampleRate, 0.05);
    level.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (get ("level")));
}

void SpecterProcessor::readSettings()
{
    auto& s = settings;
    s.osc1Wave = (int) get ("osc1wave");
    s.osc2Wave = (int) get ("osc2wave");
    s.osc2Ratio = std::pow (2.0f, (get ("osc2semi") + get ("osc2fine") * 0.01f) / 12.0f);
    s.oscMix = get ("oscmix") * 0.01f;
    s.fm = get ("fm") * 0.01f;
    s.unison = unisonCounts[(int) get ("unison")];
    s.detune = get ("detune") * 0.01f;
    s.sub = get ("sub") * 0.01f;
    s.noise = get ("noise") * 0.01f;
    s.cutoff = get ("cutoff");
    s.reso = get ("reso") * 0.01f;
    s.envAmt = get ("envamt") * 0.01f;
    s.filterType = (int) get ("ftype");
    s.lfoRate = get ("lforate");
    s.lfoDepth = get ("lfodepth") * 0.01f;
    s.lfoDest = (int) get ("lfodest");
    s.glideSeconds = get ("glide") * 0.001f;
    s.mono = get ("mono") > 0.5f;
    s.amp = { get ("attack"), get ("decay"), get ("sustain") * 0.01f, get ("release") };
    s.filter = { get ("fatk"), get ("fdec"), 0.0f, get ("release") };
}

void SpecterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    if (buffer.getNumSamples() == 0 || buffer.getNumChannels() < 2)
        return;

    // Some hosts send more samples than they promised in prepareToPlay. The effects hold buffers of the
    // promised size, so work through an oversized block in pieces.
    for (int pos = 0; pos < buffer.getNumSamples(); pos += maxBlock)
    {
        const int n = juce::jmin (maxBlock, buffer.getNumSamples() - pos);
        juce::AudioBuffer<float> piece (buffer.getArrayOfWritePointers(), 2, pos, n);
        juce::MidiBuffer pieceMidi;
        pieceMidi.addEvents (midi, pos, n, -pos);
        processPiece (piece, pieceMidi);
    }
}

void SpecterProcessor::processPiece (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const int n = buffer.getNumSamples();
    readSettings();
    keyboard.processNextMidiBuffer (midi, 0, n, true);
    synthOwner->renderNextBlock (buffer, midi, 0, n);

    int sounding = 0;
    for (int i = 0; i < synthOwner->getNumVoices(); ++i)
        sounding += synthOwner->getVoice (i)->isVoiceActive() ? 1 : 0;
    activeVoices.store (sounding);

    auto* l = buffer.getWritePointer (0);
    auto* r = buffer.getWritePointer (1);

    if (const float d = get ("drive") * 0.01f; d > 0.001f)
    {
        const float pre = 1.0f + 5.0f * d, post = 1.0f / (1.0f + 1.5f * d);
        for (int i = 0; i < n; ++i)
        {
            l[i] = std::tanh (l[i] * pre) * post;
            r[i] = std::tanh (r[i] * pre) * post;
        }
    }

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> ctx (block);
    chorus.setMix (get ("chorus") * 0.005f);
    chorus.process (ctx);

    // ping-pong delay, one third of a second
    const float delayMix = get ("delay") * 0.005f;
    const int size = delayBuffer.getNumSamples();
    auto* dl = delayBuffer.getWritePointer (0);
    auto* dr = delayBuffer.getWritePointer (1);
    for (int i = 0; i < n; ++i)
    {
        const float outL = dl[delayPos], outR = dr[delayPos];
        dl[delayPos] = l[i] + outR * 0.42f;
        dr[delayPos] = r[i] * 0.2f + outL * 0.42f;
        l[i] += outL * delayMix;
        r[i] += outR * delayMix;
        delayPos = (delayPos + 1) % size;
    }

    const float wet = get ("reverb") * 0.01f;
    reverb.setParameters ({ 0.72f, 0.45f, wet * 0.45f, 1.0f - wet * 0.25f, 1.0f, 0.0f });
    reverb.process (ctx);

    level.setTargetValue (juce::Decibels::decibelsToGain (get ("level")));
    level.applyGain (buffer, n);
    limiter.process (buffer, -0.3f);

    outPeak[0].store (buffer.getMagnitude (0, 0, n));
    outPeak[1].store (buffer.getMagnitude (1, 0, n));
    for (int i = 0; i < n; ++i)
    {
        fifo[fifoIndex++] = 0.5f * (l[i] + r[i]);
        if (fifoIndex == scopeSize)
        {
            fifoIndex = 0;
            const juce::SpinLock::ScopedTryLockType lock (scopeLock);
            if (lock.isLocked())
            {
                std::copy (std::begin (fifo), std::end (fifo), std::begin (ready));
                blockReady.store (true);
            }
        }
    }
}

bool SpecterProcessor::pullScopeBlock (float* dest)
{
    if (! blockReady.load())
        return false;
    const juce::SpinLock::ScopedLockType lock (scopeLock);
    std::copy (std::begin (ready), std::end (ready), dest);
    blockReady.store (false);
    return true;
}

void SpecterProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void SpecterProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            currentPreset = juce::jlimit (0, specter::numPresets - 1, (int) state.getProperty ("preset", 0));
            apvts.replaceState (state);
            // Push every restored value back through its parameter. Without this, an on/off parameter a host
            // had left at an in-between value keeps that value, because the stored state looks unchanged.
            for (auto* param : getParameters())
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
                    ranged->setValueNotifyingHost (ranged->convertTo0to1 (apvts.getRawParameterValue (ranged->getParameterID())->load()));
        }
}

juce::AudioProcessorEditor* SpecterProcessor::createEditor() { return new SpecterEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SpecterProcessor(); }
