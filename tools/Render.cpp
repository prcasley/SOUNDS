// Offline renderer: runs a WAV file through the Monarch chain.
//   MonarchRender in.wav out.wav [id=value ...] [--arise]
// ids are the plugin's parameter ids (power, tilt, glue, aura, width, ceiling, target).
// --arise repeats the render, moving POWER until the file's loudness reaches the target.
#include "PluginProcessor.h"

static float renderOnce (MonarchProcessor& proc, const juce::AudioBuffer<float>& in, juce::AudioBuffer<float>& out, double sr)
{
    const int block = 512;
    proc.setPlayConfigDetails (2, 2, sr, block);
    proc.prepareToPlay (sr, block);
    out.makeCopyOf (in);
    juce::MidiBuffer midi;
    double energy = 0.0;
    int counted = 0;
    for (int pos = 0; pos < out.getNumSamples(); pos += block)
    {
        const int n = juce::jmin (block, out.getNumSamples() - pos);
        juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, pos, n);
        proc.processBlock (view, midi);
        const float l = proc.lufs.load();
        if (l > -50.0f) { energy += std::pow (10.0, l / 10.0); ++counted; }
    }
    return counted > 0 ? (float) (10.0 * std::log10 (energy / counted)) : -100.0f;
}

int main (int argc, char** argv)
{
    if (argc < 3) { std::printf ("usage: MonarchRender in.wav out.wav [id=value ...] [--arise]\n"); return 2; }
    juce::ScopedJuceInitialiser_GUI gui;
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    const auto inFile = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (inFile));
    if (reader == nullptr) { std::printf ("cannot read %s\n", argv[1]); return 2; }
    juce::AudioBuffer<float> in (2, (int) reader->lengthInSamples), out;
    reader->read (&in, 0, in.getNumSamples(), 0, true, true);
    if (reader->numChannels == 1) in.copyFrom (1, 0, in, 0, 0, in.getNumSamples());

    MonarchProcessor proc;
    bool arise = false;
    for (int i = 3; i < argc; ++i)
    {
        const juce::String arg (argv[i]);
        if (arg == "--arise") { arise = true; continue; }
        const auto id = arg.upToFirstOccurrenceOf ("=", false, false);
        auto* param = proc.apvts.getParameter (id);
        if (param == nullptr) { std::printf ("unknown parameter %s\n", id.toRawUTF8()); return 2; }
        param->setValueNotifyingHost (param->convertTo0to1 (arg.fromFirstOccurrenceOf ("=", false, false).getFloatValue()));
    }

    float lufs = renderOnce (proc, in, out, reader->sampleRate);
    if (arise)
    {
        auto* power = proc.apvts.getParameter ("power");
        const float target = proc.apvts.getRawParameterValue ("target")->load();
        for (int pass = 0; pass < 6 && std::abs (target - lufs) > 0.2f; ++pass)
        {
            const float now = proc.apvts.getRawParameterValue ("power")->load();
            const float next = juce::jlimit (0.0f, 100.0f, now + (target - lufs) * 100.0f / MonarchProcessor::maxDriveDb);
            if (std::abs (next - now) < 0.05f) break;
            power->setValueNotifyingHost (power->convertTo0to1 (next));
            lufs = renderOnce (proc, in, out, reader->sampleRate);
        }
    }

    const auto outFile = juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]);
    outFile.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (outFile), reader->sampleRate, 2, 24, {}, 0));
    if (writer == nullptr) { std::printf ("cannot write %s\n", argv[2]); return 2; }
    writer->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
    std::printf ("%s  loudness %.1f LUFS  peak %.2f dBFS  power %.1f\n", outFile.getFileName().toRawUTF8(), lufs,
                 juce::Decibels::gainToDecibels (out.getMagnitude (0, out.getNumSamples())), proc.apvts.getRawParameterValue ("power")->load());
    return 0;
}
