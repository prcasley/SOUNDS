// Headless check and audio tour for Specter: plays every preloaded instrument, checks the output,
// writes one WAV with all of them back to back, and saves a picture of the editor.
//   SpecterDemo tour.wav [screenshot.png]
#include "SpecterEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    SpecterProcessor proc;
    const double sr = 44100.0;
    const int block = 512;
    proc.setPlayConfigDetails (0, 2, sr, block);
    proc.prepareToPlay (sr, block);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto* editor = dynamic_cast<SpecterEditor*> (ed.get());

    juce::AudioBuffer<float> tour (2, 0);
    juce::AudioBuffer<float> buf (2, block);
    bool ok = true;

    for (int p = 0; p < proc.getNumPrograms(); ++p)
    {
        proc.setCurrentProgram (p);
        const juce::String category (specter::presets[p].category);
        const bool low = category == "BASS";
        const bool mono = proc.apvts.getRawParameterValue ("mono")->load() > 0.5f;
        // a short phrase: bass lines and leads play single notes, everything else plays a chord progression
        struct Note { double on, off; int note; };
        std::vector<Note> notes;
        const int root = low ? 36 : 60;
        if (mono || low)
            for (auto [t, semis] : { std::pair { 0.0, 0 }, { 0.5, 0 }, { 1.0, 3 }, { 1.5, 7 }, { 2.0, 5 }, { 2.5, 0 } })
                notes.push_back ({ t, t + 0.42, root + semis });
        else
            for (auto [t, chord] : { std::pair { 0.0, std::array<int, 3> { 0, 3, 7 } }, { 1.5, std::array<int, 3> { -4, 0, 3 } } })
                for (int semis : chord)
                    notes.push_back ({ t, t + 1.3, root + semis });
        const double seconds = 4.2;
        const int total = (int) (seconds * sr);
        juce::AudioBuffer<float> part (2, total);
        float peak = 0.0f, energy = 0.0f;
        bool finite = true;
        for (int pos = 0; pos < total; pos += block)
        {
            const int n = juce::jmin (block, total - pos);
            juce::MidiBuffer midi;
            for (const auto& note : notes)
            {
                const int on = (int) (note.on * sr), off = (int) (note.off * sr);
                if (on >= pos && on < pos + n)   midi.addEvent (juce::MidiMessage::noteOn (1, note.note, 0.85f), on - pos);
                if (off >= pos && off < pos + n) midi.addEvent (juce::MidiMessage::noteOff (1, note.note), off - pos);
            }
            juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), 2, n);
            proc.processBlock (view, midi);
            for (int c = 0; c < 2; ++c)
            {
                part.copyFrom (c, pos, view, c, 0, n);
                for (int i = 0; i < n; ++i)
                {
                    const float v = view.getSample (c, i);
                    finite = finite && std::isfinite (v);
                    peak = juce::jmax (peak, std::abs (v));
                    energy += v * v;
                }
            }
            if (pos % (block * 3) == 0)
                editor->tick();
        }
        const float rms = juce::Decibels::gainToDecibels (std::sqrt (energy / (float) (total * 2)), -100.0f);
        const bool good = finite && peak <= 0.967f && rms > -40.0f;
        ok = ok && good;
        std::printf ("%-8s %-14s peak %5.2f  level %6.1f dB  %s\n", specter::presets[p].category, specter::presets[p].name, peak, rms, good ? "ok" : "PROBLEM");

        // let tails die before the next instrument so nothing bleeds across
        juce::MidiBuffer none;
        for (int i = 0; i < 400; ++i) { buf.clear(); proc.processBlock (buf, none); }
        const int old = tour.getNumSamples();
        tour.setSize (2, old + total, true);
        for (int c = 0; c < 2; ++c)
            tour.copyFrom (c, old, part, c, 0, total);
    }

    if (argc > 1)
    {
        auto file = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
        file.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (file), sr, 2, 24, {}, 0));
        writer->writeFromAudioSampleBuffer (tour, 0, tour.getNumSamples());
    }
    if (argc > 2)
    {
        proc.setCurrentProgram (8);
        juce::MidiBuffer midi;
        for (int note : { 48, 55, 60, 63, 67 })
            midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), 0);
        for (int i = 0; i < 120; ++i)
        {
            proc.processBlock (buf, midi);
            midi.clear();
            if (i % 3 == 0) editor->tick();
        }
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        auto out = juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]);
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat().writeImageToStream (image, stream);
    }
    std::printf (ok ? "PASS\n" : "FAIL\n");
    return ok ? 0 : 1;
}
