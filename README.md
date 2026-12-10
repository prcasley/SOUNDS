# Monarch

A mastering plugin built like a piece of rack hardware, with an LCD, LED meters and an interface that reacts to the music.
Loads in FL Studio, Ableton Live, Reaper, Cubase and other hosts as a VST3 (and Audio Unit on macOS).

![Monarch](docs/screenshot.png)

## What it does

A rack-style mastering processor. Signal runs left to right through five modules:

| Module | Controls |
|---|---|
| **TONE** | **TRIM** input gain. **LOW**, **TILT** and **AIR** shape bass, overall balance and top end. **LOW CUT** switch: off, 20, 30 or 40 Hz. A small display draws the resulting curve. |
| **GLUE** | **AMOUNT** of compression. **MIX** blends the uncompressed signal back in. **ATTACK** switch: 1, 3, 10 or 30 ms. **RELEASE** switch: 100, 220, 450 or 800 ms. |
| **AURA** | **AMOUNT** of saturation. **MODE** switch: TAPE (smooth), TUBE (asymmetric, warmer), CLIP (hard edge). |
| **WIDTH** | **WIDTH** of the stereo image; 100% leaves it alone. **MONO BASS** switch folds everything below 80, 120 or 200 Hz to mono. |
| **LIMIT** | **CEILING** the output never exceeds. **RELEASE** switch: fast, medium or slow. |

Top row:

- **POWER** (the big encoder): gain into the chain, 0 to +18 dB.
- **ARISE**: listens to what is playing and moves POWER until loudness reaches **TARGET**. It leaves every
  other control alone, so pick a preset or dial a sound first. Play the loudest part before pressing it.
- **PRESET** buttons step through eight factory presets (also visible to the host as programs).
- **COMPARE A/B** keeps two versions of the settings and flips between them. The two slots last while the
  window is open.
- **LCD**: preset, spectrum, loudness, peak, gain reduction, and **MIX RANK** (S is within 0.75 dB of the
  target, E is more than 8 dB away).
- **Meters**: input, gain reduction, output.

Double-click any control to reset it.

### Limits to know about

- The loudness reading approximates short-term LUFS. It is not a certified BS.1770 meter.
- The limiter is a look-ahead sample-peak limiter, not a true-peak one. Leave about 1 dB of ceiling for streaming.
- The limiter adds 2 ms of latency, which the plugin reports to the host.
- No user-saved presets yet; the host's own preset system saves and restores all settings.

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
Source/Presets.h          factory presets
Source/Look.*             hardware drawing: knobs, switches, LEDs, buttons, fonts
Source/PluginEditor.*     the front panel and its animation
Resources/fonts/          embedded typefaces (Open Font License)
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
