# Monarch Drum Kit Vol. 1

17 one-shots and a demo beat. 44.1 kHz, 24-bit stereo WAV. Royalty-free: every sound is synthesised
from maths by `tools/make_kit.py` and processed through the Monarch chain; no outside samples are used.

| Sound | Length | What it is |
|---|---|---|
| Kick_Abyss | 0.74 s | Deep, long kick. Lowest tone 46 Hz |
| Kick_Dagger | 0.39 s | Short, punchy kick with a sharp click |
| Kick_Gate | 0.54 s | Distorted hard kick |
| 808_Shadow_C | 2.24 s | Long 808, tuned to C (65.4 Hz) |
| 808_Reaper_C | 1.44 s | Distorted 808 with a pitch glide, tuned to C |
| Snare_Fang | 0.44 s | Full snare, body at 185 Hz |
| Snare_Ash | 0.34 s | Light, noisy snare |
| Clap_Summon | 0.49 s | Four-layer clap |
| Rim_Bone | 0.16 s | Rimshot |
| Hat_Closed_Needle | 0.13 s | Tight closed hat |
| Hat_Closed_Dust | 0.16 s | Softer closed hat for rolls |
| Hat_Open_Veil | 0.64 s | Open hat |
| Perc_Rune | 0.84 s | Bell-like percussion at A (880 Hz) |
| Perc_Knock | 0.29 s | Wooden knock |
| Crash_Rift | 2.44 s | Crash |
| FX_Riser_Arise | 1.81 s | Rising noise sweep |
| FX_Impact_Domain | 2.54 s | Sub impact |
| Demo_Beat_140bpm | 17 s | All of the above in a pattern, mastered by Monarch to -10 LUFS |

Checks run on every build of the kit: each one-shot peaks at -0.5 dBFS with no clipped samples, no DC
offset, and a silent tail; both 808s are within 10 cents of C.

**FL Studio:** drag the folder into the Browser, or drop a WAV onto a Channel Rack slot. The 808s are
tuned to C, so set the sampler's root note to C5 and they play in key.

Rebuild: `python3 tools/make_kit.py path/to/MonarchRender`
