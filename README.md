# Monarch

A one-screen mastering plugin with a dark animated interface that reacts to the music.
Loads in FL Studio, Ableton Live, Reaper, Cubase and other hosts as a VST3 (and Audio Unit on macOS).

![Monarch](docs/screenshot.png)

## What it does

Signal chain, left to right:

| Control | What it changes |
|---|---|
| **POWER** (the orb) | Gain into the chain, 0 to +18 dB. Drag the orb. |
| **TILT** | Tone balance. Right is brighter, left is warmer. |
| **GLUE** | Compression. One knob moves threshold and ratio together. |
| **AURA** | Saturation blended into the signal. |
| **WIDTH** | Stereo spread. 100% leaves it alone, 0% is mono. |
| **CEILING** | Limiter. Output never goes above this level. |

**ARISE** listens to what is playing, sets a starting chain, and steers POWER until the loudness
reaches **TARGET**. Play the loudest part of the track before pressing it. Every knob stays editable
afterwards. Double-click a knob to reset it.

**MIX RANK** shows how close the loudness is to the target: S is within 0.75 dB, E is more than 8 dB away.

### Limits to know about

- The loudness reading approximates short-term LUFS. It is not a certified BS.1770 meter.
- The limiter is a look-ahead sample-peak limiter, not a true-peak one. Leave about 1 dB of ceiling for streaming.
- The limiter adds 2 ms of latency, which the plugin reports to the host.
- No presets or A/B compare yet.

## Install (Windows)

1. Open the **Actions** tab of this repository, pick the latest successful **Build** run, and download `Monarch-Windows`.
2. Copy the `Monarch.vst3` folder into `C:\Program Files\Common Files\VST3\`.
3. In FL Studio: Options > Manage plugins > Find installed plugins. Monarch appears under Effects.

## Build from source

Needs CMake 3.22+ and a C++17 compiler. JUCE 8.0.4 is downloaded on the first configure.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

The plugin is written to `build/Monarch_artefacts/Release/VST3/`.

Self-test (processes audio, presses ARISE, checks the ceiling, saves a screenshot):

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DMONARCH_TOOLS=ON
cmake --build build --config Release --target MonarchSelfTest
./build/MonarchSelfTest_artefacts/Release/MonarchSelfTest screenshot.png
```

## Layout

```
Source/Dsp.h              compressor and loudness meter
Source/PluginProcessor.*  parameters and the audio chain
Source/PluginEditor.*     the interface and its animation
tools/SelfTest.cpp        headless check
tools/Render.cpp          command-line renderer: WAV in, mastered WAV out
tools/make_kit.py         builds and measures the BEETS kit
kits/beets-beat-kit/      BEETS beat kit (17 one-shots, demo beat, cover art, licence)
art/beets/                source for the BEETS cover and box art
DESIGN.md                 colours, type, layout and motion rules
```

## Licence note

Monarch is built with [JUCE](https://juce.com). Before distributing builds, choose one of JUCE's
licence options (open-source under AGPLv3, or a JUCE licence) and add the matching licence file here.
