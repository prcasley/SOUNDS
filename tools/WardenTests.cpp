// Stress tests for Warden. Prints PASS only if every check holds.
// With a file name as the first argument it also saves a picture of the front panel.
#include "WardenEditor.h"
#include "TestKit.h"

using namespace testkit;

static std::unique_ptr<WardenProcessor> make (double sr, int block, int channels = 2)
{
    auto p = std::make_unique<WardenProcessor>();
    if (channels == 1)
    {
        juce::AudioProcessor::BusesLayout mono;
        mono.inputBuses.add (juce::AudioChannelSet::mono());
        mono.outputBuses.add (juce::AudioChannelSet::mono());
        check (p->setBusesLayout (mono), "mono layout accepted");
    }
    p->setRateAndBufferSizeDetails (sr, block);
    p->prepareToPlay (sr, block);
    return p;
}

/** Steady-state level of a tone through the strip with one control changed from INIT. */
static float through (const char* id, float v, float hz, float gain = 0.1f, int channel = 0)
{
    auto p = make (48000.0, 512);
    if (juce::String (id).isNotEmpty())
        setParam (p->apvts, id, v);
    const auto out = run (*p, tone (48000.0, 1.5, hz, gain), 512);
    return rmsDb (out, channel, 36000, 30000);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::Random rng (2026);

    section ("1. INIT changes nothing, and bypass is bit-exact");
    {
        auto p = make (48000.0, 512);
        const auto in = noise (48000.0, 1.0, 0.4f, rng);
        const auto out = run (*p, in, 512);
        float worst = 0.0f;
        for (int c = 0; c < 2; ++c)
            for (int i = 4800; i < in.getNumSamples(); ++i)
                worst = juce::jmax (worst, std::abs (in.getSample (c, i) - out.getSample (c, i)));
        check (worst < 1.0e-4f, juce::String::formatted ("INIT is transparent (largest change %.6f)", worst));

        p->setCurrentProgram (2);
        setParam (p->apvts, "bypass", 1.0f);
        const auto bypassed = run (*p, in, 512);
        bool same = true;
        for (int c = 0; c < 2 && same; ++c)
            for (int i = 0; i < in.getNumSamples() && same; ++i)
                same = in.getSample (c, i) == bypassed.getSample (c, i);
        check (same, "bypass is bit-exact");
    }

    section ("2. silence in gives silence out, for every preset");
    {
        auto p = make (48000.0, 512);
        for (int i = 0; i < p->getNumPrograms(); ++i)
        {
            p->setCurrentProgram (i);
            juce::AudioBuffer<float> in (2, 24000);
            in.clear();
            check (peak (run (*p, in, 512)) < 1.0e-6f, "silent output on " + p->getProgramName (i));
        }
    }

    section ("3. every preset at 3 sample rates and 4 buffer sizes stays finite and sensible");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int block : { 16, 37, 512, 2048 })
        {
            auto p = make (sr, block);
            for (int i = 0; i < p->getNumPrograms(); ++i)
            {
                p->setCurrentProgram (i);
                const auto out = run (*p, noise (sr, 0.4, 0.5f, rng), block);
                check (isFinite (out) && peak (out) > 0.001f && peak (out) < 8.0f,
                       juce::String::formatted ("%s at %.0f Hz, block %d (peak %.3f)", p->getProgramName (i).toRawUTF8(), sr, block, peak (out)));
            }
        }

    section ("4. each control does what it says");
    {
        const float base = through ("", 0.0f, 1000.0f);
        check (through ("out", 6.0f, 1000.0f) - base > 5.8f && through ("out", 6.0f, 1000.0f) - base < 6.2f, "OUTPUT +6 adds 6 dB");
        check (through ("lowgain", 9.0f, 50.0f) - through ("", 0.0f, 50.0f) > 6.0f, "LOW boosts bass");
        check (through ("highgain", 9.0f, 14000.0f) - through ("", 0.0f, 14000.0f) > 6.0f, "HIGH boosts treble");
        check (through ("midgain", 9.0f, 1000.0f) - base > 8.0f, "MID boosts at its frequency");
        check (std::abs (through ("midgain", 9.0f, 60.0f) - through ("", 0.0f, 60.0f)) < 1.0f, "MID leaves the bass alone");
        check (through ("", 0.0f, 40.0f) - through ("hpf", 200.0f, 40.0f) > 20.0f, "LOW CUT removes rumble");
        check (std::abs (through ("hpf", 200.0f, 2000.0f) - through ("", 0.0f, 2000.0f)) < 0.5f, "LOW CUT leaves the mids alone");
        check (through ("", 0.0f, 1000.0f, 0.5f) - through ("thresh", -30.0f, 1000.0f, 0.5f) > 8.0f, "COMP turns loud signals down");
        check (std::abs (through ("thresh", -10.0f, 1000.0f, 0.01f) - through ("", 0.0f, 1000.0f, 0.01f)) < 0.2f, "COMP leaves quiet signals alone");
        check (through ("", 0.0f, 1000.0f, 0.001f) - through ("gate", -30.0f, 1000.0f, 0.001f) > 30.0f, "GATE closes on quiet signals");
        check (std::abs (through ("gate", -30.0f, 1000.0f, 0.5f) - through ("", 0.0f, 1000.0f, 0.5f)) < 0.2f, "GATE stays open on loud signals");
        check (through ("", 0.0f, 9000.0f, 0.4f) - through ("deess", 100.0f, 9000.0f, 0.4f) > 5.0f, "DE-ESS cuts loud highs");
        check (std::abs (through ("deess", 100.0f, 300.0f, 0.4f) - through ("", 0.0f, 300.0f, 0.4f)) < 1.0f, "DE-ESS leaves the body alone");
        check (through ("pan", -100.0f, 1000.0f, 0.1f, 1) < -80.0f, "PAN hard left silences the right");
        check (through ("pan", 100.0f, 1000.0f, 0.1f, 0) < -80.0f, "PAN hard right silences the left");
        check (through ("pan", -100.0f, 1000.0f, 0.1f, 0) - base > 2.5f, "PAN keeps the level up on the side it moves to");
        check (through ("drive", 100.0f, 200.0f, 0.5f) > through ("", 0.0f, 200.0f, 0.5f), "DRIVE thickens the signal");
    }

    section ("5. the drawn EQ curve matches what the audio does");
    {
        auto p = make (48000.0, 512);
        p->setCurrentProgram (1);
        for (auto id : { "thresh", "gate", "deess", "drive" })
            setParam (p->apvts, id, juce::String (id) == "gate" ? -80.0f : 0.0f);
        setParam (p->apvts, "makeup", 0.0f);
        for (float hz : { 60.0f, 350.0f, 3000.0f, 12000.0f })
        {
            const auto in = tone (48000.0, 1.5, hz, 0.05f);
            const auto out = run (*p, in, 512);
            const float measured = rmsDb (out, 0, 36000, 30000) - rmsDb (in, 0, 36000, 30000);
            double mag = 1.0;
            for (int s = p->lowCutActive() ? 0 : 1; s < 4; ++s)
                mag *= p->makeStage (s, 48000.0)->getMagnitudeForFrequency (hz, 48000.0);
            const float drawn = (float) juce::Decibels::gainToDecibels (mag);
            check (std::abs (measured - drawn) < 0.3f, juce::String::formatted ("%.0f Hz: drawn %.2f dB, measured %.2f dB", hz, drawn, measured));
        }
    }

    section ("6. random settings never produce bad audio (300 rounds, nasty inputs)");
    {
        auto p = make (44100.0, 512);
        for (int round = 0; round < 300; ++round)
        {
            randomise (*p, rng);
            juce::AudioBuffer<float> in = round % 4 == 0 ? noise (44100.0, 0.1, 4.0f, rng)
                                        : round % 4 == 1 ? noise (44100.0, 0.1, 1.0e-30f, rng)
                                        : round % 4 == 2 ? tone (44100.0, 0.1, 30.0f, 1.0f, 2, true)
                                                         : tone (44100.0, 0.1, 19000.0f, 1.0f);
            check (isFinite (run (*p, in, 1 + rng.nextInt (512))), "finite output in fuzz round " + juce::String (round));
        }
    }

    section ("7. settings survive save and reload");
    for (int round = 0; round < 20; ++round)
    {
        auto a = make (48000.0, 512);
        a->setCurrentProgram (rng.nextInt (a->getNumPrograms()));
        randomise (*a, rng);
        juce::MemoryBlock state;
        a->getStateInformation (state);
        std::vector<float> saved;
        for (auto* param : a->getParameters()) saved.push_back (param->getValue());
        for (auto* param : a->getParameters()) param->setValue (rng.nextFloat());
        a->setStateInformation (state.getData(), (int) state.getSize());
        auto b = make (48000.0, 512);
        b->setStateInformation (state.getData(), (int) state.getSize());
        bool same = a->getCurrentProgram() == b->getCurrentProgram();
        for (int i = 0; i < a->getParameters().size(); ++i)
            same = same && std::abs (a->getParameters()[i]->getValue() - saved[(size_t) i]) < 1.0e-5f
                        && std::abs (b->getParameters()[i]->getValue() - saved[(size_t) i]) < 1.0e-5f;
        check (same, "state round trip " + juce::String (round));
    }

    section ("8. mono tracks and host edge cases");
    {
        auto m = make (48000.0, 256, 1);
        m->setCurrentProgram (4);
        const auto out = run (*m, noise (48000.0, 0.5, 0.5f, rng, 1), 256);
        check (isFinite (out) && peak (out) > 0.01f, "mono track works");

        auto p = make (44100.0, 512);
        p->setCurrentProgram (1);
        juce::AudioBuffer<float> empty (2, 0);
        juce::MidiBuffer midi;
        p->processBlock (empty, midi);
        const auto in = noise (44100.0, 0.3, 0.5f, rng);
        check (isFinite (run (*p, in, 8192)), "block larger than prepared size");
        p->prepareToPlay (96000.0, 64);
        p->prepareToPlay (22050.0, 4096);
        check (isFinite (run (*p, in, 4096)), "survives sample-rate changes");
        const char junk[] = "not a saved state";
        p->setStateInformation (junk, (int) sizeof (junk));
        p->setStateInformation (nullptr, 0);
        check (true, "garbage state is ignored");
    }

    section ("9. the window opens, animates and closes repeatedly");
    {
        auto p = make (48000.0, 512);
        for (int i = 0; i < 6; ++i)
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
            auto* editor = dynamic_cast<WardenEditor*> (ed.get());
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
            p->setCurrentProgram (1);
            setParam (p->apvts, "bypass", 0.0f);
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
            auto* editor = dynamic_cast<WardenEditor*> (ed.get());
            for (int t = 0; t < 60; ++t)
            {
                auto in = noise (48000.0, 0.05, 0.12f, rng);
                in.addFrom (0, 0, tone (48000.0, 0.05, 180.0f, 0.4f), 0, 0, in.getNumSamples());
                in.addFrom (1, 0, tone (48000.0, 0.05, 180.0f, 0.4f), 1, 0, in.getNumSamples());
                run (*p, in, 512);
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
