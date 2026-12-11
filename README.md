# The Monarch suite

Four plugins that share one futuristic glass interface. All load in FL Studio, Ableton Live, Reaper,
Cubase and other hosts as VST3 (and Audio Unit on macOS).

| Plugin | Job | Where it goes |
|---|---|---|
| **Specter S-1** | Makes the sounds: a synth with 16 preloaded instruments | An instrument track |
| **Warden W-1** | Mixes one track: gate, EQ, compressor, de-esser, drive, pan | Every track that needs shaping |
| **Monarch M-1** | Masters the song: tone, glue, saturation, width, limiter, one-press auto-master | The master channel |
| **Oracle O-1** | Shows the sound and checks it: spectrum, stereo field, loudness, a checklist | Last on the master channel |

![Specter](docs/specter.png)

![Warden](docs/warden.png)

![Monarch](docs/screenshot.png)

![Oracle](docs/oracle.png)

# BEETS GO

A beat studio that runs in a web browser, so it works on a phone, tablet, Windows PC or Mac with nothing
to install. It is one file: `web/beets-go/index.html`.

![BEETS GO](docs/beets-go.png)

It is laid out like a DAW, with the views those programs share:

- **Transport bar**: PLAY, PAT or SONG (loop one pattern, or play the playlist), a bar.beat.step display,
  tempo, a metronome CLICK and swing.
- **Channel rack**: seven drum rows of 16 steps under a beat ruler, each with a mute. Six kits (Trap,
  Drill, Boom Bap, House, 808, Lo-Fi) and seven styles that write a beat and set the tempo. SHOW WHERE
  HITS GO marks where the chosen style puts its hits so you can tap them in yourself. Two lanes at the
  bottom mirror the bass and melody.
- **Piano roll**: bass (five sounds, including an 808 with drill-style glide) or melody (nine sounds,
  up to six notes per step, optional chord mode). Piano keys down the side; the root and the current
  pattern's chord rows are marked.
- **Playlist**: up to 16 bars of colour-coded pattern clips. Tap a bar to paint it with the selected pattern.
- **Mixer**: seven channel strips with faders, meters and mutes, plus a master strip with drive and glue.
- **Theory**: every note is locked to the chosen key and scale. Lists the chords the scale makes (Roman
  numerals, correct sharps or flats), offers seven progressions, and can write chords, a bass line on
  their roots, and a melody that lands on chord notes.
- **Guide**: a five-step checklist (drums, bass, melody, arrange, mix and export) that ticks itself off,
  with a plain-language tip for whatever view is open.
- **File**: MP3 export, and beat codes for moving a beat between devices.

![Piano roll](docs/beets-go-roll.png)

Limits: the sounds are synthesised, not recorded samples; no audio recording or sample import; one bar
per pattern; no live collaboration.

Check it: `node tools/test_beets_go.js` (needs Playwright with Chromium). It must print `PASS`.

# Monarch

## What it does

Signal runs left to right through five modules:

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
- **PRESET** buttons step through 14 factory presets: eight for the master, six for single instruments
  and buses (drums, 808, vocal, keys, synth, guitar). The host sees them as programs.
- **COMPARE A/B** keeps two versions of the settings and flips between them. The two slots last while the
  window is open.
- **MATCH**: when on, BYPASS plays the untouched signal at the same loudness as the processed one, so
  you judge the sound and not the volume.
- **HUD**: preset, spectrum, loudness against target, true peak, gain reduction, and **MIX RANK** (S is within 0.75 dB of the
  target, E is more than 8 dB away).
- **Meters**: input, gain reduction, output. Small displays in the modules show the EQ curve, the
  saturation curve, stereo phase, and gain-reduction history.

Double-click any control to reset it.

### Limits to know about

- The loudness reading uses the BS.1770 weighting but a simple 1 s average, so it tracks short-term LUFS
  closely without being a standard meter. Use Oracle for exact loudness.
- The limiter is a look-ahead sample-peak limiter. The HUD shows a 4x-oversampled true-peak reading
  beside it; leave about 1 dB of ceiling for streaming.
- The limiter adds 2 ms of latency, which the plugin reports to the host.
- No user-saved presets yet; the host's own preset system saves and restores all settings.

# Specter

A polyphonic synth with instruments ready to play. Step through them with the INSTRUMENT buttons,
play the on-screen keyboard or send MIDI.

| Category | Instruments |
|---|---|
| Keys | Glass Keys, Velvet EP, Night Organ |
| Bass | Abyss 808, Shadow Reese, Rubber Bass |
| Lead | Monarch Lead, Saw Blade |
| Pad | Violet Pad, Glass Choir |
| Pluck | Neon Pluck, Crystal Pluck |
| Bell, Brass, Strings, FX | Rune Bell, Iron Brass, Night Strings, Dark Sweep |

Every instrument is a starting point: all controls stay live.

- **OSC**: two oscillators (sine, saw, square, triangle), mix, tuning, FM from oscillator 2 into 1,
  unison of 1 to 7 voices with detune, a sub oscillator and noise.
- **FILTER**: low-pass, band-pass or high-pass, with its own attack and decay. The big encoder is the
  cutoff; RESO and ENV AMT sit beside it.
- **AMP**: attack, decay, sustain, release.
- **MOD**: one LFO aimed at pitch or filter, glide, and a MONO switch for basses and leads.
- **FX**: drive, chorus, ping-pong delay, reverb. A limiter on the output prevents clipping.

Limits: 16 voices, no user-saved presets yet (the host saves all settings), no wavetable import, and the
delay time is fixed.

# Warden

A channel strip for one track. Pick a **TRACK TYPE** preset (vocal lead, rap vocal, ad-lib, kick, snare,
hats, 808, bass, keys, guitar, pad, drum bus) and adjust from there.

- **GATE**: silences the track when it drops below THRESHOLD. Fully left is off.
- **EQ**: LOW CUT, then LOW, MID and HIGH bands, each with its own frequency; MID also has width (Q).
  The display draws the exact curve over the track's live spectrum.
- **COMP**: THRESHOLD, RATIO (2, 4, 8 or 20 to 1), ATTACK, RELEASE and MAKEUP gain.
- **TONE**: DE-ESS turns down harsh "s" sounds; DRIVE adds saturation.
- **OUTPUT** (the big encoder) and **PAN**.

Limits: fixed band types (no extra bands), one de-ess frequency, no sidechain input.

# Oracle

A visualizer. It never changes the audio; it only measures. Put it last on the master channel.

- **SPECTRUM**: what frequencies are playing, with peak hold.
- **STEREO FIELD**: each moment of sound as a dot. A tall thin shape is mono; a wide cloud is wide;
  a shape lying flat means left and right are cancelling each other.
- **LUFS**: momentary, short-term and integrated loudness against your **TARGET** (-14 for streaming,
  -10 loud, -8 club).
- **CHECKS**: a plain-language list of what is right and wrong: loudness against target, true peak,
  clipping, dynamics, phase, low-end mono, tonal balance and DC offset. Each line says what to fix.
- **BALANCE**: low, mid and high level, with a bracket showing where each usually sits in a finished mix.
- **FREEZE** holds the display. **RESET** restarts the long-term readings.

Loudness follows ITU-R BS.1770 (K-weighting, 400 ms blocks, two-stage gating) and reads the EBU
reference tone within 0.15 dB in the tests. It has not been through formal certification. The BALANCE
ranges and the DYNAMICS threshold are rules of thumb, not standards.

## Install (Windows)

1. Open the **Actions** tab of this repository, pick the latest successful **Build** run, and download `Plugins-Windows`.
2. Copy the four `.vst3` folders (`Specter`, `Warden`, `Monarch`, `Oracle`) into `C:\Program Files\Common Files\VST3\`.
3. In FL Studio: Options > Manage plugins > Find installed plugins. Specter appears under Generators, the other three under Effects.

## Build from source

Needs CMake 3.22+ and a C++17 compiler. JUCE 8.0.4 is downloaded on the first configure.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Each plugin is written to `build/<Name>_artefacts/Release/VST3/`.

Self-test (processes audio, presses ARISE, checks the ceiling, saves a screenshot):

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DMONARCH_TOOLS=ON
cmake --build build --config Release --target MonarchSelfTest
./build/MonarchSelfTest_artefacts/Release/MonarchSelfTest screenshot.png
```

Stress tests (every preset at several sample rates and buffer sizes, random-setting fuzzing, save and
reload, tuning, edge cases). Each prints `PASS` or lists what failed:

```bash
cmake --build build --config Release --target MonarchTests SpecterTests WardenTests OracleTests
for p in Monarch Specter Warden Oracle; do ./build/${p}Tests_artefacts/Release/${p}Tests; done
```

The GitHub build also runs [pluginval](https://github.com/Tracktion/pluginval) at strictness 10 on
Windows, macOS and Linux.

Specter check (plays every instrument, checks the output, writes an audio tour):

```bash
cmake --build build --config Release --target SpecterDemo
./build/SpecterDemo_artefacts/Release/SpecterDemo tour.wav specter.png
```

## Layout

```
Source/Dsp.h              compressor and loudness meter
Source/PluginProcessor.*  parameters and the audio chain
Source/Presets.h          factory presets
Source/Look.*             shared drawing: light-ring knobs, encoder, glass panels, selectors, fonts
Source/Console.*          shared front-panel base used by Warden and Oracle
Specter/                  the synth: engine, instruments, front panel
Warden/                   the mixing channel strip
Oracle/                   the visualizer; OracleChecks.h holds the checklist rules
tools/SpecterDemo.cpp     Specter check and audio tour
tools/MonarchTests.cpp    Monarch stress tests
tools/SpecterTests.cpp    Specter stress tests
tools/WardenTests.cpp     Warden stress tests
tools/OracleTests.cpp     Oracle stress tests, including loudness reference tones
tools/TestKit.h           shared test helpers
tools/test_beets_go.js    BEETS GO browser checks
web/beets-go/index.html   BEETS GO, the browser beat studio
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

All four plugins are built with [JUCE](https://juce.com). Before distributing builds, choose one of JUCE's
licence options (open-source under AGPLv3, or a JUCE licence) and add the matching licence file here.
