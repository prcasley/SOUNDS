// Stress tests for Specter. Prints PASS only if every check holds.
#include "SpecterEditor.h"
#include "TestKit.h"

using namespace testkit;

static std::unique_ptr<SpecterProcessor> make (double sr, int block)
{
    auto p = std::make_unique<SpecterProcessor>();
    p->setRateAndBufferSizeDetails (sr, block);
    p->prepareToPlay (sr, block);
    return p;
}

struct Note { double on, off; int note; float velocity = 0.8f; };

static juce::AudioBuffer<float> play (SpecterProcessor& p, double sr, double seconds, int block, const std::vector<Note>& notes)
{
    juce::AudioBuffer<float> silence (2, (int) (sr * seconds));
    silence.clear();
    return run (p, silence, block, [&] (int pos, int n, juce::MidiBuffer& midi)
    {
        for (const auto& note : notes)
        {
            const int on = (int) (note.on * sr), off = (int) (note.off * sr);
            if (on >= pos && on < pos + n)   midi.addEvent (juce::MidiMessage::noteOn (1, note.note, note.velocity), on - pos);
            if (off >= pos && off < pos + n) midi.addEvent (juce::MidiMessage::noteOff (1, note.note), off - pos);
        }
    });
}

/** Pitch of a steady tone from its rising zero crossings. */
static float measureHz (const juce::AudioBuffer<float>& b, double sr, int start, int end)
{
    int first = -1, last = -1, count = 0;
    for (int i = start + 1; i < end; ++i)
        if (b.getSample (0, i - 1) <= 0.0f && b.getSample (0, i) > 0.0f)
        {
            if (first < 0) first = i;
            last = i;
            ++count;
        }
    return count > 1 ? (float) ((count - 1) * sr / (double) (last - first)) : 0.0f;
}

static void plainSine (SpecterProcessor& p)
{
    p.setCurrentProgram (0);
    for (auto [id, v] : { std::pair { "osc1wave", 0.0f }, { "oscmix", 0.0f }, { "fm", 0.0f }, { "unison", 0.0f }, { "sub", 0.0f }, { "noise", 0.0f },
                          { "cutoff", 18000.0f }, { "reso", 0.0f }, { "envamt", 0.0f }, { "attack", 0.001f }, { "sustain", 100.0f },
                          { "release", 0.05f }, { "lfodepth", 0.0f }, { "lfodest", 0.0f }, { "glide", 0.0f }, { "mono", 0.0f }, { "drive", 0.0f },
                          { "chorus", 0.0f }, { "delay", 0.0f }, { "reverb", 0.0f }, { "level", -12.0f } })
        setParam (p.apvts, id, v);
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::Random rng (2026);
    constexpr float ceiling = 0.9662f; // -0.3 dBFS output limiter

    section ("1. every instrument at 3 sample rates and 4 buffer sizes: sounds, stays finite, never clips");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int block : { 16, 37, 512, 2048 })
        {
            auto p = make (sr, block);
            for (int i = 0; i < p->getNumPrograms(); ++i)
            {
                p->setCurrentProgram (i);
                const auto out = play (*p, sr, 1.2, block, { { 0.0, 0.9, 36 }, { 0.0, 0.9, 48 }, { 0.1, 0.9, 60 }, { 0.2, 0.9, 67 }, { 0.3, 0.9, 84, 1.0f } });
                const bool ok = isFinite (out) && peak (out) <= ceiling * 1.0001f && peak (out) > 0.01f;
                check (ok, juce::String::formatted ("%s at %.0f Hz, block %d (peak %.4f)", p->getProgramName (i).toRawUTF8(), sr, block, peak (out)));
                play (*p, sr, 0.3, block, {});
            }
        }

    section ("2. silent with no notes, and every instrument fades to silence after release");
    {
        auto p = make (44100.0, 512);
        check (peak (play (*p, 44100.0, 0.5, 512, {})) < 1.0e-6f, "no notes, no sound");
        for (int i = 0; i < p->getNumPrograms(); ++i)
        {
            p->setCurrentProgram (i);
            const auto out = play (*p, 44100.0, 22.0, 512, { { 0.0, 0.5, 60 }, { 0.0, 0.5, 64 } });
            const int n = out.getNumSamples();
            const float tail = rmsDb (out, 0, n - 22050, 22050);
            check (tail < -80.0f, juce::String::formatted ("%s tail ends (%.1f dB after 21 s)", p->getProgramName (i).toRawUTF8(), tail));
            check (p->activeVoices.load() == 0, p->getProgramName (i) + " frees its voices");
        }
    }

    section ("3. tuning");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        auto p = make (sr, 512);
        plainSine (*p);
        for (auto [note, hz] : { std::pair { 69, 440.0f }, { 57, 220.0f }, { 36, 65.406f }, { 96, 2093.0f } })
        {
            const auto out = play (*p, sr, 1.5, 512, { { 0.0, 1.4, note } });
            const float got = measureHz (out, sr, (int) (sr * 0.3), (int) (sr * 1.3));
            const float cents = 1200.0f * std::log2 (got / hz);
            check (std::abs (cents) < 2.0f, juce::String::formatted ("note %d at %.0f Hz: %.2f Hz, %+.2f cents", note, sr, got, cents));
            play (*p, sr, 0.3, 512, {});
        }
    }
    {
        auto p = make (48000.0, 512);
        plainSine (*p);
        juce::AudioBuffer<float> silence (2, 72000);
        silence.clear();
        const auto out = run (*p, silence, 512, [] (int pos, int, juce::MidiBuffer& midi)
        {
            if (pos == 0)
            {
                midi.addEvent (juce::MidiMessage::pitchWheel (1, 16383), 0);
                midi.addEvent (juce::MidiMessage::noteOn (1, 69, 0.8f), 1);
            }
        });
        const float cents = 1200.0f * std::log2 (measureHz (out, 48000.0, 14400, 62400) / 440.0f);
        check (std::abs (cents - 200.0f) < 3.0f, juce::String::formatted ("pitch wheel up is two semitones (%+.1f cents)", cents));
    }
    {
        auto p = make (48000.0, 512);
        plainSine (*p);
        setParam (p->apvts, "oscmix", 100.0f);
        setParam (p->apvts, "osc2wave", 0.0f);
        setParam (p->apvts, "osc2semi", 12.0f);
        setParam (p->apvts, "osc2fine", 0.0f);
        const auto out = play (*p, 48000.0, 1.5, 512, { { 0.0, 1.4, 69 } });
        const float cents = 1200.0f * std::log2 (measureHz (out, 48000.0, 14400, 62400) / 880.0f);
        check (std::abs (cents) < 2.0f, juce::String::formatted ("oscillator 2 at +12 is an octave up (%+.2f cents)", cents));
    }

    section ("4. more notes than voices");
    {
        auto p = make (48000.0, 256);
        p->setCurrentProgram (8);
        std::vector<Note> pile;
        for (int i = 0; i < 48; ++i)
            pile.push_back ({ 0.01 * i, 2.0, 30 + i });
        const auto out = play (*p, 48000.0, 1.0, 256, pile);
        check (isFinite (out) && peak (out) <= ceiling * 1.0001f, "48 held notes stay clean");
        check (p->activeVoices.load() <= 16, "never more than 16 voices (" + juce::String (p->activeVoices.load()) + ")");
    }

    section ("5. mono mode");
    {
        auto p = make (48000.0, 256);
        plainSine (*p);
        setParam (p->apvts, "mono", 1.0f);
        setParam (p->apvts, "glide", 60.0f);
        const auto out = play (*p, 48000.0, 2.0, 256, { { 0.0, 1.9, 57 }, { 0.5, 1.8, 69 } });
        check (p->activeVoices.load() <= 1, "one voice in mono mode (" + juce::String (p->activeVoices.load()) + ")");
        const float cents = 1200.0f * std::log2 (measureHz (out, 48000.0, 62400, 84000) / 440.0f);
        check (std::abs (cents) < 3.0f, juce::String::formatted ("glides to the new note (%+.1f cents from it)", cents));
        const auto after = play (*p, 48000.0, 1.0, 256, {});
        check (rmsDb (after, 0, 36000, 12000) < -80.0f, "mono note releases when the key lifts");
    }

    section ("6. random settings and random playing never produce bad audio (200 rounds)");
    {
        auto p = make (44100.0, 128);
        for (int round = 0; round < 200; ++round)
        {
            randomise (*p, rng);
            std::vector<Note> notes;
            for (int i = 0; i < 12; ++i)
            {
                const double on = rng.nextDouble() * 0.2;
                notes.push_back ({ on, on + rng.nextDouble() * 0.1, rng.nextInt (128), rng.nextFloat() });
            }
            const auto out = play (*p, 44100.0, 0.3, 1 + rng.nextInt (512), notes);
            check (isFinite (out) && peak (out) <= ceiling * 1.0001f, juce::String::formatted ("fuzz round %d (peak %.4f)", round, peak (out)));
        }
        p->setCurrentProgram (0);
        const auto out = play (*p, 44100.0, 1.0, 128, { { 0.2, 0.6, 60 } });
        check (isFinite (out) && peak (out) > 0.01f, "still plays normally after fuzzing");
    }

    section ("7. settings survive save and reload");
    for (int round = 0; round < 20; ++round)
    {
        auto a = make (48000.0, 512);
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
        for (int i = 0; i < a->getParameters().size(); ++i)
            same = same && std::abs (a->getParameters()[i]->getValue() - b->getParameters()[i]->getValue()) < 1.0e-5f;
        check (same, "state round trip " + juce::String (round));
    }

    section ("8. host edge cases");
    {
        auto p = make (44100.0, 512);
        juce::AudioBuffer<float> empty (2, 0);
        juce::MidiBuffer midi;
        p->processBlock (empty, midi);
        check (true, "zero-length block");
        juce::AudioBuffer<float> silence (2, 4410);
        silence.clear();
        const auto out = run (*p, silence, 512, [] (int pos, int, juce::MidiBuffer& m)
        {
            if (pos == 0)
                for (int i = 0; i < 20; ++i)
                {
                    m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 5);   // on and off in the same sample, repeated
                    m.addEvent (juce::MidiMessage::noteOff (1, 60), 5);
                    m.addEvent (juce::MidiMessage::allNotesOff (1), 6);
                    m.addEvent (juce::MidiMessage::noteOff (1, 99), 7);        // a note that was never on
                }
        });
        check (isFinite (out), "same-sample note on/off, stray note-offs");
        p->prepareToPlay (96000.0, 64);
        p->prepareToPlay (22050.0, 2048);
        const auto again = play (*p, 22050.0, 0.5, 2048, { { 0.0, 0.4, 60 } });
        check (isFinite (again) && peak (again) > 0.01f, "survives sample-rate changes");
    }

    section ("9. the window opens, animates and closes repeatedly");
    {
        auto p = make (48000.0, 512);
        for (int i = 0; i < 6; ++i)
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
            auto* editor = dynamic_cast<SpecterEditor*> (ed.get());
            check (editor != nullptr && ed->getWidth() > 0, "editor created");
            p->keyboard.noteOn (1, 60, 0.8f); // as if the on-screen keyboard was clicked
            play (*p, 48000.0, 0.2, 512, {});
            for (int t = 0; t < 40; ++t)
            {
                if (t % 10 == 0) randomise (*p, rng);
                editor->tick();
            }
            p->keyboard.noteOff (1, 60, 0.0f);
            check (ed->createComponentSnapshot (ed->getLocalBounds()).isValid(), "editor paints");
        }
    }

    return finish();
}
