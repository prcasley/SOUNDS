// Stress tests for Oracle. Prints PASS only if every check holds.
// With a file name as the first argument it also saves a picture of the front panel.
#include "OracleEditor.h"
#include "TestKit.h"

using namespace testkit;

static std::unique_ptr<OracleProcessor> make (double sr, int block)
{
    auto p = std::make_unique<OracleProcessor>();
    p->setRateAndBufferSizeDetails (sr, block);
    p->prepareToPlay (sr, block);
    return p;
}

static oracle::Readings measure (const juce::AudioBuffer<float>& in, double sr = 48000.0, int block = 512)
{
    auto p = make (sr, block);
    run (*p, in, block);
    return p->getReadings();
}

static const oracle::Check& find (const std::array<oracle::Check, 8>& checks, const char* name)
{
    for (const auto& c : checks)
        if (juce::String (c.name) == name)
            return c;
    return checks[0];
}

/** Something shaped like a finished mix: bass, mids and a little top, slightly different left and right. */
static juce::AudioBuffer<float> mixLike (double sr, double seconds, float gain, juce::Random& rng)
{
    auto b = tone (sr, seconds, 60.0f, 0.55f * gain);
    const auto mid = tone (sr, seconds, 700.0f, 0.30f * gain);
    const auto top = noise (sr, seconds, 0.05f * gain, rng);
    for (int c = 0; c < 2; ++c)
    {
        b.addFrom (c, 0, mid, c, 0, b.getNumSamples());
        b.addFrom (c, 0, top, c, 0, b.getNumSamples());
    }
    // a pulse four times a second, so it has peaks above its average like real music
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float env = 0.35f + 0.65f * (float) std::exp (-10.0 * std::fmod (i / sr, 0.25));
        b.setSample (0, i, b.getSample (0, i) * env);
        b.setSample (1, i, b.getSample (1, i) * env);
    }
    return b;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::Random rng (2026);

    section ("1. the audio is never changed");
    for (int block : { 16, 37, 512, 2048 })
    {
        auto p = make (48000.0, block);
        const auto in = noise (48000.0, 0.5, 0.9f, rng);
        const auto out = run (*p, in, block);
        bool same = true;
        for (int c = 0; c < 2 && same; ++c)
            for (int i = 0; i < in.getNumSamples() && same; ++i)
                same = in.getSample (c, i) == out.getSample (c, i);
        check (same, "bit-exact pass-through at block " + juce::String (block));
    }

    section ("2. loudness matches the broadcast standard's reference tones");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        // EBU reference: a stereo 1 kHz sine peaking at -23 dBFS reads -23.0 LUFS
        const auto r = measure (tone (sr, 8.0, 1000.0f, juce::Decibels::decibelsToGain (-23.0f)), sr);
        check (std::abs (r.integrated + 23.0f) < 0.15f, juce::String::formatted ("integrated at %.0f Hz: %.2f LUFS (expect -23.0)", sr, r.integrated));
        check (std::abs (r.shortTerm + 23.0f) < 0.15f, juce::String::formatted ("short-term at %.0f Hz: %.2f LUFS", sr, r.shortTerm));
        check (std::abs (r.momentary + 23.0f) < 0.15f, juce::String::formatted ("momentary at %.0f Hz: %.2f LUFS", sr, r.momentary));
    }
    {
        auto oneSide = tone (48000.0, 8.0, 1000.0f, juce::Decibels::decibelsToGain (-23.0f));
        oneSide.clear (1, 0, oneSide.getNumSamples());
        const auto r = measure (oneSide);
        check (std::abs (r.integrated + 26.0f) < 0.15f, juce::String::formatted ("one speaker only reads 3 dB lower: %.2f LUFS (expect -26.0)", r.integrated));

        const auto loud = measure (tone (48000.0, 8.0, 1000.0f, juce::Decibels::decibelsToGain (-13.0f)));
        check (std::abs (loud.integrated + 13.0f) < 0.15f, juce::String::formatted ("10 dB more level reads 10 dB louder: %.2f LUFS", loud.integrated));

        // gating: 10 s of music-level tone followed by 10 s of near silence must still read the tone's level
        auto gated = tone (48000.0, 20.0, 1000.0f, juce::Decibels::decibelsToGain (-20.0f));
        gated.applyGain (0, 480000, 480000, 0.001f);
        gated.applyGain (1, 480000, 480000, 0.001f);
        const auto g = measure (gated);
        check (std::abs (g.integrated + 20.0f) < 0.3f, juce::String::formatted ("quiet passages are gated out: %.2f LUFS (expect -20.0)", g.integrated));

        // bass counts for less than midrange, as the standard's weighting requires
        const auto bass = measure (tone (48000.0, 8.0, 50.0f, juce::Decibels::decibelsToGain (-23.0f)));
        check (bass.integrated < -26.0f, juce::String::formatted ("50 Hz is weighted down: %.2f LUFS", bass.integrated));
    }

    section ("3. true peak, phase, clipping and DC readings");
    {
        const auto r = measure (tone (48000.0, 4.0, 997.0f, 0.5f));
        check (std::abs (r.truePeakMax + 6.02f) < 0.2f, juce::String::formatted ("true peak of a half-scale sine: %.2f dB (expect -6.02)", r.truePeakMax));
        check (r.correlation > 0.99f, "identical left and right read +1 phase");
        check (r.clips == 0 && std::abs (r.dc) < 0.001f, "a clean sine has no clipping and no DC");

        // a sine at a quarter of the sample rate, sampled between its peaks: samples read -3 dB, the true peak is 0 dB
        juce::AudioBuffer<float> between (2, 96000);
        for (int i = 0; i < between.getNumSamples(); ++i)
            for (int c = 0; c < 2; ++c)
                between.setSample (c, i, (float) std::sin (juce::MathConstants<double>::halfPi * i + juce::MathConstants<double>::pi * 0.25));
        const auto tp = measure (between);
        check (peak (between) < 0.72f && tp.truePeakMax > -0.5f, juce::String::formatted ("finds peaks between samples (samples %.2f, true peak %.2f dB)", peak (between), tp.truePeakMax));

        check (measure (tone (48000.0, 4.0, 300.0f, 0.3f, 2, true)).correlation < -0.99f, "inverted right channel reads -1 phase");
        auto wide = noise (48000.0, 4.0, 0.3f, rng);
        check (std::abs (measure (wide).correlation) < 0.15f, "unrelated left and right read near 0");

        auto clipped = tone (48000.0, 2.0, 200.0f, 3.0f);
        for (int c = 0; c < 2; ++c)
            juce::FloatVectorOperations::clip (clipped.getWritePointer (c), clipped.getReadPointer (c), -1.0f, 1.0f, clipped.getNumSamples());
        check (measure (clipped).clips > 100, "counts clipped peaks");

        auto offset = tone (48000.0, 6.0, 500.0f, 0.2f);
        for (int c = 0; c < 2; ++c)
            juce::FloatVectorOperations::add (offset.getWritePointer (c), 0.1f, offset.getNumSamples());
        check (std::abs (measure (offset).dc - 0.1f) < 0.01f, "measures DC offset");

        const auto lowT = measure (tone (48000.0, 6.0, 60.0f, 0.3f)), midT = measure (tone (48000.0, 6.0, 1000.0f, 0.3f)), highT = measure (tone (48000.0, 6.0, 9000.0f, 0.3f));
        check (lowT.low > -1.0f && lowT.high < -30.0f, "a bass tone lands in the LOW band");
        check (midT.mid > -1.0f && midT.low < -20.0f, "a mid tone lands in the MID band");
        check (highT.high > -1.0f && highT.low < -30.0f, "a treble tone lands in the HIGH band");
    }

    section ("4. the checklist tells good sound from bad");
    {
        using S = oracle::State;
        const auto silent = oracle::evaluate (measure (tone (48000.0, 2.0, 1000.0f, 0.0f)), -14.0f);
        check (find (silent, "LOUDNESS").state == S::waiting, "silence: still listening, no verdict");

        // a healthy mix, gain-set to land on -14 LUFS
        auto good = mixLike (48000.0, 10.0, 1.0f, rng);
        good.applyGain (juce::Decibels::decibelsToGain (-14.0f - measure (good).integrated));
        const auto goodR = measure (good);
        const auto ok = oracle::evaluate (goodR, -14.0f);
        int warnings = 0;
        for (const auto& c : ok)
        {
            warnings += c.state == S::warn ? 1 : 0;
            if (c.state == S::warn)
                std::printf ("    (good mix flagged: %s %s)\n", c.name, c.message.toRawUTF8());
        }
        check (warnings == 0, juce::String::formatted ("a healthy mix at target passes every check (%.1f LUFS, peak %.1f)", goodR.integrated, goodR.truePeakMax));

        check (find (oracle::evaluate (goodR, -8.0f), "LOUDNESS").state == S::warn, "too quiet for the target is flagged");
        auto hot = good;
        hot.applyGain (4.0f);
        const auto hotR = measure (hot);
        check (find (oracle::evaluate (hotR, -14.0f), "LOUDNESS").state == S::warn, "too loud is flagged");
        check (find (oracle::evaluate (hotR, -14.0f), "TRUE PEAK").state == S::warn, "peaks over -1 dBTP are flagged");
        for (int c = 0; c < 2; ++c)
            juce::FloatVectorOperations::clip (hot.getWritePointer (c), hot.getReadPointer (c), -1.0f, 1.0f, hot.getNumSamples());
        const auto crushed = oracle::evaluate (measure (hot), -8.0f);
        check (find (crushed, "CLIPPING").state == S::warn, "clipping is flagged");

        auto square = tone (48000.0, 10.0, 200.0f, 0.3f);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < square.getNumSamples(); ++i)
                square.setSample (c, i, square.getSample (c, i) > 0.0f ? 0.3f : -0.3f);
        check (find (oracle::evaluate (measure (square), -10.0f), "DYNAMICS").state == S::warn, "a flat-lined signal is flagged as crushed");

        const auto phase = oracle::evaluate (measure (tone (48000.0, 10.0, 80.0f, 0.3f, 2, true)), -14.0f);
        check (find (phase, "PHASE").state == S::warn, "out-of-phase sound is flagged");
        check (find (phase, "LOW-END MONO").state == S::warn, "wide bass is flagged");
        check (find (oracle::evaluate (measure (tone (48000.0, 10.0, 50.0f, 0.3f)), -14.0f), "BALANCE").message == "BASS HEAVY", "all-bass sound reads BASS HEAVY");
        check (find (oracle::evaluate (measure (tone (48000.0, 10.0, 9000.0f, 0.3f)), -14.0f), "BALANCE").state == S::warn, "all-treble sound is flagged");
        auto offset = good;
        for (int c = 0; c < 2; ++c)
            juce::FloatVectorOperations::add (offset.getWritePointer (c), 0.05f, offset.getNumSamples());
        check (find (oracle::evaluate (measure (offset), -14.0f), "DC OFFSET").state == S::warn, "DC offset is flagged");
    }

    section ("5. reset clears the long-term readings");
    {
        auto p = make (48000.0, 512);
        run (*p, tone (48000.0, 5.0, 1000.0f, 2.0f), 512);
        check (p->getReadings().integrated > -10.0f && p->getReadings().truePeakMax > 0.0f, "readings build up");
        p->requestReset();
        run (*p, tone (48000.0, 5.0, 1000.0f, juce::Decibels::decibelsToGain (-30.0f)), 512);
        const auto r = p->getReadings();
        check (std::abs (r.integrated + 30.0f) < 0.3f && r.truePeakMax < -25.0f && r.clips == 0,
               juce::String::formatted ("after reset only the new audio counts (%.1f LUFS, peak %.1f)", r.integrated, r.truePeakMax));
    }

    section ("6. hostile input never breaks the meters (300 rounds)");
    {
        auto p = make (44100.0, 512);
        for (int round = 0; round < 300; ++round)
        {
            randomise (*p, rng);
            juce::AudioBuffer<float> in = round % 5 == 0 ? noise (44100.0, 0.1, 50.0f, rng)
                                        : round % 5 == 1 ? noise (44100.0, 0.1, 1.0e-30f, rng)
                                        : round % 5 == 2 ? tone (44100.0, 0.1, 30.0f, 1.0f, 2, true)
                                        : round % 5 == 3 ? tone (44100.0, 0.1, 21000.0f, 1.0f)
                                                         : noise (44100.0, 0.1, 0.3f, rng);
            if (round % 50 == 49) // a host glitch: not-a-number and infinite samples
            {
                in.setSample (0, 10, std::numeric_limits<float>::quiet_NaN());
                in.setSample (1, 20, std::numeric_limits<float>::infinity());
            }
            run (*p, in, 1 + rng.nextInt (512));
            const auto r = p->getReadings();
            const bool finite = std::isfinite (r.momentary) && std::isfinite (r.shortTerm) && std::isfinite (r.integrated) && std::isfinite (r.truePeakMax)
                             && std::isfinite (r.correlation) && std::isfinite (r.lowCorrelation) && std::isfinite (r.low) && std::isfinite (r.mid)
                             && std::isfinite (r.high) && std::isfinite (r.dc);
            check (finite && r.correlation >= -1.001f && r.correlation <= 1.001f, "readings stay sane in round " + juce::String (round));
        }
        p->requestReset();
        run (*p, tone (44100.0, 6.0, 1000.0f, juce::Decibels::decibelsToGain (-23.0f)), 512);
        check (std::abs (p->getReadings().integrated + 23.0f) < 0.3f, juce::String::formatted ("still measures correctly afterwards (%.2f LUFS)", p->getReadings().integrated));
    }

    section ("7. settings survive save and reload, and host edge cases");
    for (int round = 0; round < 10; ++round)
    {
        auto a = make (48000.0, 512);
        randomise (*a, rng);
        juce::MemoryBlock state;
        a->getStateInformation (state);
        std::vector<float> saved;
        for (auto* param : a->getParameters()) saved.push_back (param->getValue());
        for (auto* param : a->getParameters()) param->setValue (rng.nextFloat());
        a->setStateInformation (state.getData(), (int) state.getSize());
        bool same = true;
        for (int i = 0; i < a->getParameters().size(); ++i)
            same = same && std::abs (a->getParameters()[i]->getValue() - saved[(size_t) i]) < 1.0e-5f;
        check (same, "state round trip " + juce::String (round));
    }
    {
        auto p = make (44100.0, 512);
        juce::AudioBuffer<float> empty (2, 0);
        juce::MidiBuffer midi;
        p->processBlock (empty, midi);
        const auto in = noise (44100.0, 0.3, 0.5f, rng);
        check (isFinite (run (*p, in, 8192)), "block larger than prepared size");
        p->prepareToPlay (96000.0, 64);
        p->prepareToPlay (22050.0, 4096);
        run (*p, in, 4096);
        check (std::isfinite (p->getReadings().momentary), "survives sample-rate changes");
        juce::AudioProcessor::BusesLayout mono;
        mono.inputBuses.add (juce::AudioChannelSet::mono());
        mono.outputBuses.add (juce::AudioChannelSet::mono());
        auto m = std::make_unique<OracleProcessor>();
        check (m->setBusesLayout (mono), "mono layout accepted");
        m->setRateAndBufferSizeDetails (48000.0, 512);
        m->prepareToPlay (48000.0, 512);
        run (*m, tone (48000.0, 6.0, 1000.0f, juce::Decibels::decibelsToGain (-23.0f), 1), 512);
        check (std::abs (m->getReadings().integrated + 26.0f) < 0.3f, juce::String::formatted ("mono track measures correctly (%.2f LUFS)", m->getReadings().integrated));
    }

    section ("8. the window opens, animates and closes repeatedly");
    {
        auto p = make (48000.0, 512);
        for (int i = 0; i < 6; ++i)
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
            auto* editor = dynamic_cast<OracleEditor*> (ed.get());
            check (editor != nullptr && ed->getWidth() > 0, "editor created");
            for (int t = 0; t < 40; ++t)
            {
                if (t % 10 == 0) { randomise (*p, rng); run (*p, noise (48000.0, 0.1, 0.3f, rng), 512); }
                editor->tick();
            }
            check (ed->createComponentSnapshot (ed->getLocalBounds()).isValid(), "editor paints");
        }
        if (argc > 1)
        {
            testkit::setParam (p->apvts, "freeze", 0.0f);
            testkit::setParam (p->apvts, "profile", 0.0f);
            testkit::setParam (p->apvts, "speed", 1.0f);
            p->requestReset();
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
            auto* editor = dynamic_cast<OracleEditor*> (ed.get());
            auto mix = mixLike (48000.0, 8.0, 1.0f, rng);
            // widen it a little and push it too loud, so the picture shows the checklist catching something
            for (int s = 0; s < mix.getNumSamples(); ++s)
                mix.setSample (1, s, mix.getSample (1, s) + 0.08f * (float) std::sin (s * 0.31));
            mix.applyGain (juce::Decibels::decibelsToGain (-9.5f - measure (mix).integrated));
            for (int pos = 0; pos + 1600 <= mix.getNumSamples(); pos += 1600)
            {
                juce::AudioBuffer<float> piece (2, 1600);
                for (int c = 0; c < 2; ++c) piece.copyFrom (c, 0, mix, c, pos, 1600);
                run (*p, piece, 512);
                editor->tick();
            }
            auto file = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
            file.deleteFile();
            juce::FileOutputStream stream (file);
            juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f), stream);
        }
    }

    return finish();
}
