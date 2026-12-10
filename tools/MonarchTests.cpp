// Stress tests for Monarch. Prints PASS only if every check holds.
#include "PluginEditor.h"
#include "TestKit.h"

using namespace testkit;

static std::unique_ptr<MonarchProcessor> make (double sr, int block, int channels = 2)
{
    auto p = std::make_unique<MonarchProcessor>();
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

static void neutral (MonarchProcessor& p)
{
    for (auto [id, v] : { std::pair { "power", 0.0f }, { "trim", 0.0f }, { "low", 0.0f }, { "tilt", 0.0f }, { "air", 0.0f }, { "lowcut", 0.0f },
                          { "glue", 0.0f }, { "gluemix", 100.0f }, { "aura", 0.0f }, { "width", 100.0f }, { "monobass", 0.0f },
                          { "ceiling", 0.0f }, { "bypass", 0.0f }, { "match", 0.0f } })
        setParam (p.apvts, id, v);
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::Random rng (2026);

    section ("1. silence in gives silence out, for every preset");
    {
        auto p = make (48000.0, 512);
        for (int i = 0; i < p->getNumPrograms(); ++i)
        {
            p->setCurrentProgram (i);
            juce::AudioBuffer<float> in (2, 48000);
            in.clear();
            const auto out = run (*p, in, 512);
            check (peak (out) < 1.0e-6f, "silent output on preset " + p->getProgramName (i));
        }
    }

    section ("2. bypass passes audio through untouched");
    {
        auto p = make (48000.0, 256);
        setParam (p->apvts, "bypass", 1.0f);
        const auto in = noise (48000.0, 1.0, 0.5f, rng);
        const auto out = run (*p, in, 256);
        bool same = true;
        for (int c = 0; c < 2 && same; ++c)
            for (int i = 0; i < in.getNumSamples() && same; ++i)
                same = in.getSample (c, i) == out.getSample (c, i);
        check (same, "bypass is bit-exact");
    }

    section ("3. ceiling is never exceeded: every preset, 3 sample rates, 4 buffer sizes, hot input, full power");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int block : { 16, 37, 512, 2048 })
        {
            auto p = make (sr, block);
            for (int i = 0; i < p->getNumPrograms(); ++i)
            {
                p->setCurrentProgram (i);
                setParam (p->apvts, "power", 100.0f);
                setParam (p->apvts, "trim", 12.0f);
                auto in = noise (sr, 0.4, 0.9f, rng);
                in.addFrom (0, 0, tone (sr, 0.4, 55.0f, 1.2f), 0, 0, in.getNumSamples());
                const auto out = run (*p, in, block);
                const float ceiling = juce::Decibels::decibelsToGain (p->apvts.getRawParameterValue ("ceiling")->load());
                const bool ok = isFinite (out) && peak (out) <= ceiling * 1.0001f;
                check (ok, juce::String::formatted ("ceiling held: %s at %.0f Hz, block %d (peak %.4f, ceiling %.4f)",
                                                    p->getProgramName (i).toRawUTF8(), sr, block, peak (out), ceiling));
            }
        }

    section ("4. random settings never produce bad audio (300 rounds, nasty inputs)");
    {
        auto p = make (44100.0, 128);
        for (int round = 0; round < 300; ++round)
        {
            randomise (*p, rng);
            juce::AudioBuffer<float> in;
            switch (round % 5)
            {
                case 0: in = noise (44100.0, 0.1, 4.0f, rng); break;                       // far over full scale
                case 1: in = noise (44100.0, 0.1, 1.0e-30f, rng); break;                   // denormal range
                case 2: in = tone (44100.0, 0.1, 0.0f, 0.0f); in.applyGain (0.0f);
                        for (int c = 0; c < 2; ++c) for (int i = 0; i < in.getNumSamples(); ++i) in.setSample (c, i, 0.8f); break; // DC
                case 3: in = tone (44100.0, 0.1, 30.0f, 1.0f, 2, true); break;             // out-of-phase bass
                default: in = tone (44100.0, 0.1, 19000.0f, 1.0f); break;                  // near Nyquist
            }
            const auto out = run (*p, in, 1 + rng.nextInt (512));
            const bool bypassed = p->apvts.getRawParameterValue ("bypass")->load() > 0.5f;
            const float ceiling = juce::Decibels::decibelsToGain (p->apvts.getRawParameterValue ("ceiling")->load());
            check (isFinite (out), "finite output in fuzz round " + juce::String (round));
            if (! bypassed)
                check (peak (out) <= ceiling * 1.0001f, "ceiling held in fuzz round " + juce::String (round));
        }
    }

    section ("5. reported latency matches the real delay");
    for (double sr : { 44100.0, 96000.0 })
    {
        auto p = make (sr, 512);
        neutral (*p);
        juce::AudioBuffer<float> in (2, 4096);
        in.clear();
        run (*p, in, 512); // let parameter smoothing settle
        in.setSample (0, 100, 0.5f);
        in.setSample (1, 100, 0.5f);
        const auto out = run (*p, in, 512);
        int at = 0;
        for (int i = 0; i < out.getNumSamples(); ++i)
            if (std::abs (out.getSample (0, i)) > std::abs (out.getSample (0, at)))
                at = i;
        check (at - 100 == p->getLatencySamples(), juce::String::formatted ("latency at %.0f Hz: measured %d, reported %d", sr, at - 100, p->getLatencySamples()));
    }

    section ("6. neutral settings leave the level alone");
    {
        auto p = make (48000.0, 512);
        neutral (*p);
        const auto in = tone (48000.0, 2.0, 1000.0f, 0.25f);
        const auto out = run (*p, in, 512);
        const float diff = rmsDb (out, 0, 48000, 40000) - rmsDb (in, 0, 48000, 40000);
        check (std::abs (diff) < 0.1f, juce::String::formatted ("unity gain at neutral (off by %.3f dB)", diff));
    }

    section ("7. settings survive save and reload");
    for (int round = 0; round < 20; ++round)
    {
        auto a = make (48000.0, 512);
        randomise (*a, rng);
        a->setCurrentProgram (rng.nextInt (a->getNumPrograms()));
        randomise (*a, rng);
        juce::MemoryBlock state;
        a->getStateInformation (state);
        {
            // a host may leave controls anywhere, including between an on/off switch's two positions,
            // before it restores a saved state: the restore must still win
            std::vector<float> saved;
            for (auto* param : a->getParameters()) saved.push_back (param->getValue());
            for (auto* param : a->getParameters()) param->setValue (rng.nextFloat());
            a->setStateInformation (state.getData(), (int) state.getSize());
            bool restored = true;
            for (int i = 0; i < a->getParameters().size(); ++i)
                restored = restored && std::abs (a->getParameters()[i]->getValue() - saved[(size_t) i]) < 1.0e-5f;
            check (restored, "restore wins over scrambled controls, round " + juce::String (round));
        }
        auto b = make (48000.0, 512);
        b->setStateInformation (state.getData(), (int) state.getSize());
        bool same = a->getCurrentProgram() == b->getCurrentProgram();
        juce::String detail;
        if (! same) detail << " program " << a->getCurrentProgram() << " vs " << b->getCurrentProgram();
        for (int i = 0; i < a->getParameters().size(); ++i)
        {
            const float va = a->getParameters()[i]->getValue(), vb = b->getParameters()[i]->getValue();
            if (std::abs (va - vb) >= 1.0e-5f)
            {
                same = false;
                detail << " [" << a->getParameters()[i]->getName (20) << " " << va << " vs " << vb << "]";
            }
        }
        check (same, "state round trip " + juce::String (round) + detail);
    }
    {
        auto p = make (48000.0, 512);
        const char junk[] = "this is not a saved state";
        p->setStateInformation (junk, (int) sizeof (junk));
        p->setStateInformation (nullptr, 0);
        check (true, "garbage state is ignored without crashing");
    }

    section ("8. mono tracks work");
    {
        auto p = make (48000.0, 256, 1);
        p->setCurrentProgram (3);
        setParam (p->apvts, "power", 100.0f);
        const auto in = noise (48000.0, 0.5, 0.9f, rng, 1);
        const auto out = run (*p, in, 256);
        const float ceiling = juce::Decibels::decibelsToGain (p->apvts.getRawParameterValue ("ceiling")->load());
        check (isFinite (out) && peak (out) <= ceiling * 1.0001f && peak (out) > 0.1f, "mono output is sane and under the ceiling");
    }

    section ("9. level-matched bypass really matches");
    {
        auto p = make (48000.0, 512);
        p->setCurrentProgram (1);
        setParam (p->apvts, "power", 40.0f);
        const auto in = noise (48000.0, 4.0, 0.05f, rng);
        run (*p, in, 512);
        const float processed = p->lufs.load();
        setParam (p->apvts, "match", 1.0f);
        setParam (p->apvts, "bypass", 1.0f);
        run (*p, in, 512);
        const float matched = p->lufs.load();
        setParam (p->apvts, "match", 0.0f);
        run (*p, in, 512);
        const float plain = p->lufs.load();
        check (std::abs (processed - matched) < 1.0f, juce::String::formatted ("matched bypass within 1 dB (processed %.1f, matched %.1f)", processed, matched));
        check (processed - plain > 3.0f, juce::String::formatted ("plain bypass is quieter, as expected (processed %.1f, plain %.1f)", processed, plain));
    }

    section ("10. individual controls do what they say");
    {
        auto sideLevel = [&] (float monoBass)
        {
            auto p = make (48000.0, 512);
            neutral (*p);
            setParam (p->apvts, "monobass", monoBass);
            const auto out = run (*p, tone (48000.0, 1.0, 60.0f, 0.25f, 2, true), 512);
            return rmsDb (out, 0, 24000, 20000);
        };
        check (sideLevel (0.0f) - sideLevel (3.0f) > 10.0f, "MONO BASS removes out-of-phase bass");

        auto rumble = [&] (float lowCut)
        {
            auto p = make (48000.0, 512);
            neutral (*p);
            setParam (p->apvts, "lowcut", lowCut);
            const auto out = run (*p, tone (48000.0, 2.0, 15.0f, 0.25f), 512);
            return rmsDb (out, 0, 48000, 40000);
        };
        check (rumble (0.0f) - rumble (3.0f) > 12.0f, "LOW CUT removes 15 Hz rumble");

        auto p = make (48000.0, 512);
        neutral (*p);
        setParam (p->apvts, "width", 0.0f);
        auto in = noise (48000.0, 0.5, 0.2f, rng);
        const auto out = run (*p, in, 512);
        float diff = 0.0f;
        for (int i = 12000; i < out.getNumSamples(); ++i)
            diff = juce::jmax (diff, std::abs (out.getSample (0, i) - out.getSample (1, i)));
        check (diff < 1.0e-5f, "WIDTH at 0% is mono");

        auto bright = [&] (const char* id, float v, float hz)
        {
            auto q = make (48000.0, 512);
            neutral (*q);
            setParam (q->apvts, id, v);
            const auto o = run (*q, tone (48000.0, 1.0, hz, 0.1f), 512);
            return rmsDb (o, 0, 24000, 20000);
        };
        check (bright ("air", 6.0f, 15000.0f) - bright ("air", 0.0f, 15000.0f) > 4.0f, "AIR lifts the top end");
        check (bright ("low", 6.0f, 40.0f) - bright ("low", 0.0f, 40.0f) > 4.0f, "LOW lifts the bass");
        check (bright ("tilt", 6.0f, 8000.0f) - bright ("tilt", -6.0f, 8000.0f) > 4.0f, "TILT brightens to the right");
        check (bright ("trim", 6.0f, 1000.0f) - bright ("trim", 0.0f, 1000.0f) > 5.5f, "TRIM adds gain");
        for (float mode : { 0.0f, 1.0f, 2.0f })
        {
            auto q = make (48000.0, 512);
            neutral (*q);
            setParam (q->apvts, "aura", 100.0f);
            setParam (q->apvts, "auramode", mode);
            const auto o = run (*q, tone (48000.0, 1.0, 100.0f, 0.5f), 512);
            float mean = 0.0f;
            for (int i = 24000; i < o.getNumSamples(); ++i) mean += o.getSample (0, i);
            mean /= (float) (o.getNumSamples() - 24000);
            check (std::abs (mean) < 0.01f, juce::String::formatted ("AURA mode %d leaves no DC offset (%.4f)", (int) mode, mean));
        }
    }

    section ("11. host edge cases");
    {
        auto p = make (44100.0, 512);
        p->setCurrentProgram (2);
        const auto in = noise (44100.0, 0.3, 0.5f, rng);
        juce::AudioBuffer<float> empty (2, 0);
        juce::MidiBuffer midi;
        p->processBlock (empty, midi);
        check (true, "zero-length block");
        const auto big = run (*p, in, 8192); // larger than the size the host promised
        check (isFinite (big), "block larger than prepared size");
        p->prepareToPlay (96000.0, 64);
        p->prepareToPlay (22050.0, 4096);
        const auto again = run (*p, in, 4096);
        check (isFinite (again) && peak (again) <= 1.0f, "survives sample-rate changes");
        p->releaseResources();
        p->prepareToPlay (48000.0, 512);
        check (isFinite (run (*p, in, 512)), "survives release and re-prepare");
    }

    section ("12. the window opens, animates and closes repeatedly");
    {
        auto p = make (48000.0, 512);
        for (int i = 0; i < 6; ++i)
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
            auto* editor = dynamic_cast<MonarchEditor*> (ed.get());
            check (editor != nullptr && ed->getWidth() > 0, "editor created");
            editor->startArise(); // with no signal: must only show a message
            run (*p, noise (48000.0, 0.2, 0.3f, rng), 512);
            editor->startArise();
            for (int t = 0; t < 40; ++t)
            {
                if (t % 10 == 0) randomise (*p, rng);
                editor->tick();
            }
            const auto image = ed->createComponentSnapshot (ed->getLocalBounds());
            check (image.isValid(), "editor paints");
        }
    }

    return finish();
}
