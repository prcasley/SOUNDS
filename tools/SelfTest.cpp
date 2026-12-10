// Headless check: runs audio through the chain, presses ARISE, and saves a picture of the editor.
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    MonarchProcessor proc;
    const double sr = 48000.0;
    const int block = 512;
    proc.setPlayConfigDetails (2, 2, sr, block);
    proc.prepareToPlay (sr, block);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto* editor = dynamic_cast<MonarchEditor*> (ed.get());

    proc.setCurrentProgram (1); // a factory preset, so the screenshot shows a real setup
    juce::Random rng (42);
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    double t = 0.0;
    float worstPeak = 0.0f;
    bool finite = true;
    auto run = [&] (double seconds, bool tickUi)
    {
        const int blocks = (int) (seconds * sr / block);
        const int blocksPerFrame = juce::jmax (1, (int) (sr / block / 30.0));
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < block; ++i, t += 1.0 / sr)
            {
                // quiet "mix": kick-like 55 Hz pulse, mid tone, some noise; about -20 LUFS
                const float env = (float) std::exp (-8.0 * std::fmod (t, 0.5));
                const float s = 0.25f * env * (float) std::sin (2.0 * 3.14159265 * 55.0 * t)
                              + 0.05f * (float) std::sin (2.0 * 3.14159265 * 440.0 * t);
                buf.setSample (0, i, s + 0.02f * (rng.nextFloat() - 0.5f));
                buf.setSample (1, i, s + 0.02f * (rng.nextFloat() - 0.5f));
            }
            proc.processBlock (buf, midi);
            worstPeak = juce::jmax (worstPeak, buf.getMagnitude (0, block));
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < block; ++i)
                    finite = finite && std::isfinite (buf.getSample (c, i));
            if (tickUi && b % blocksPerFrame == 0)
                editor->tick();
        }
    };

    run (4.0, true);
    const float before = proc.lufs.load();
    editor->startArise();
    run (11.0, true);
    const float after = proc.lufs.load();
    const float target = proc.apvts.getRawParameterValue ("target")->load();
    const float ceiling = juce::Decibels::decibelsToGain (proc.apvts.getRawParameterValue ("ceiling")->load());

    std::printf ("loudness before ARISE: %.1f LUFS\nloudness after ARISE:  %.1f LUFS (target %.1f)\n", before, after, target);
    std::printf ("power: %.1f  worst output peak: %.3f (ceiling %.3f)  finite: %s\n",
                 proc.apvts.getRawParameterValue ("power")->load(), worstPeak, ceiling, finite ? "yes" : "NO");

    if (argc > 1)
    {
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat().writeImageToStream (image, stream);
        std::printf ("saved %s\n", out.getFullPathName().toRawUTF8());
    }

    const bool ok = finite && worstPeak <= ceiling * 1.001f && std::abs (after - target) < 1.0f;
    std::printf (ok ? "PASS\n" : "FAIL\n");
    return ok ? 0 : 1;
}
