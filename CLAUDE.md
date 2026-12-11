# Monarch: notes for agents

## End goal (set by the owner, 2026-12-10)

Monarch must end up usable in three ways from one audio engine:

1. **DAW plugin** (VST3/AU) with the animated interface. This exists.
2. **API call**: send audio in, get mastered audio back, so other apps and AI tools can use it.
3. **In a browser**, including the sandboxed cloud browsers that AI apps run, with no install.

Order of work: finish and approve the plugin first, then 2 and 3.

## What that means for the code

- Keep the audio chain independent of the editor and of plugin-host details. Nothing in the DSP may
  depend on `PluginEditor` or on a host being present.
- Next structural step: move the chain out of `PluginProcessor.cpp` into a plain C++ core with no JUCE
  dependency (`Source/core/`), so the same code compiles to the plugin, a command-line renderer
  (the basis of the API), and WebAssembly (the browser build).
- "ARISE" (auto-master) logic currently lives in the editor timer. It must move into the core so the
  API and browser builds get it too.
- Parameters keep stable IDs; the API will use the same names. Never rename or remove one:
  `power`, `trim`, `low`, `tilt`, `air`, `lowcut`, `glue`, `gluemix`, `attack`, `release`, `aura`,
  `auramode`, `width`, `monobass`, `ceiling`, `limrelease`, `target`, `bypass`, `match`.
- Factory presets live in `Source/Presets.h`; add a column there when adding a parameter.

## Specter (the synth)

- Lives in `Specter/`; shares `Source/Look.*` and `Source/Dsp.h` with Monarch. Instruments are rows in
  `Specter/SpecterPresets.h`. Its parameter IDs are also stable.
- After changing it, run `SpecterDemo` (see README); it must print `PASS`.

## The suite

Four plugins, one look: Specter (makes sounds), Warden (mixes a track), Monarch (masters), Oracle
(visualizes and checks). The owner asked for this set on 2026-12-10.

- Warden lives in `Warden/`, Oracle in `Oracle/`. Both build their panels on `Source/Console.*`; use that
  base for any new plugin. Monarch and Specter predate it and have their own editor code.
- Oracle must never alter the audio; a test checks it is bit-exact.
- Loudness filters come from `monarch::kWeightingShelf/Highpass` in `Source/Dsp.h`. Do not replace them
  with a generic shelf: that reads 0.26 dB off at 1 kHz, and the reference-tone test will fail.
- Each plugin has `tools/<Name>Tests.cpp`; all four must print `PASS`.

## BEETS GO (the browser studio)

- One self-contained file, `web/beets-go/index.html`, also published as a Claude artifact. It is the first
  step of end goal 3 (in a browser). Its sounds are a JavaScript re-creation, not the C++ engines.
- The owner asked (2026-12-11) for a layout closer to FL Studio or Ableton, kept simple, with more guidance
  on making a beat properly. It uses the views DAWs share (transport, channel rack, piano roll, playlist,
  mixer) in our own theme. Do not copy another product's actual artwork, icons or colour scheme.
- The guide (`coach()`) must keep telling a beginner what to do next in whichever view is open.
- Keep it a single file with no build step. The only outside resources are Google Fonts and the lamejs MP3
  encoder from jsdelivr; an artifact's content policy blocks most other hosts.
- Inside an artifact, files can only be saved through the `downloads` capability, which does not accept WAV.
  That is why export is MP3.
- Saved beats (browser storage and beat codes) use `v: 1`. Anything read back goes through `sanitise()`;
  keep old beats loading when the format grows.
- Chord and note spelling is tested against known keys in `tools/test_beets_go.js`. Run it after any change.

## Boundary on "copying" other plugins

The owner asked (2026-12-10) to learn from the best-selling plugins. Do that from public feature
lists, manuals and published DSP techniques, and write original code. Do not decompile, disassemble or
otherwise reverse-engineer commercial plugin binaries, and do not copy their presets, wavetables, samples,
names or artwork.

## Rules

- Follow `DESIGN.md` for anything visual. No franchise art, names or logos.
- Before every commit, run all four `<Name>Tests` and the self-test (see README). All must print `PASS`.
- A bug found by hand gets a check added to the matching stress test before it is fixed.
- `tools/Render.cpp` (WAV in, mastered WAV out, with `--arise`) is the starting point for the API.
- After changing the DSP, rebuild the drum kit with `tools/make_kit.py`; it must also print `PASS`.
- Do not commit build output.
