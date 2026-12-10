#pragma once

// Factory instruments. Column order matches `specterParamIds`. Choice parameters use their index.
namespace specter
{
inline constexpr const char* specterParamIds[] = {
    "osc1wave", "osc2wave", "osc2semi", "osc2fine", "oscmix", "fm", "unison", "detune", "sub", "noise",
    "cutoff", "reso", "envamt", "ftype", "fatk", "fdec", "attack", "decay", "sustain", "release",
    "lforate", "lfodepth", "lfodest", "glide", "mono", "drive", "chorus", "delay", "reverb", "level" };

struct Preset
{
    const char* category;
    const char* name;
    float values[30];
};

// waves: 0 sine, 1 saw, 2 square, 3 triangle.  unison: 0=1 voice, 1=3, 2=5, 3=7.  ftype: 0 LP, 1 BP, 2 HP.  lfodest: 0 off, 1 pitch, 2 filter.
inline constexpr Preset presets[] = {
    //                             w1 w2 semi fine mix fm  uni det sub noi cutoff reso env  ft fatk   fdec  atk     dec   sus  rel   lfoR  lfoD dst glide mono drv cho del rev lvl
    { "KEYS",    "GLASS KEYS",    { 0, 0, 12,  0,   25, 35, 0,  0,  0,  0,  6000,  10,  20,  0, 0.001f, 0.4f, 0.002f, 1.2f, 20,  0.5f, 5.0f, 0,   0,  0,    0,   0,  30, 15, 30, -6 } },
    { "KEYS",    "VELVET EP",     { 0, 0, 24,  0,   0,  22, 0,  0,  10, 0,  4000,  5,   15,  0, 0.001f, 0.6f, 0.002f, 1.8f, 10,  0.4f, 5.0f, 0,   0,  0,    0,   8,  40, 0,  25, -5 } },
    { "KEYS",    "NIGHT ORGAN",   { 2, 0, 12,  0,   40, 0,  0,  0,  25, 0,  3000,  5,   0,   0, 0.01f,  0.3f, 0.005f, 0.3f, 100, 0.08f, 6.0f, 4,  1,  0,    0,   15, 50, 0,  20, -8 } },
    { "BASS",    "ABYSS 808",     { 0, 0, 0,   0,   0,  0,  0,  0,  40, 0,  800,   0,   30,  0, 0.001f, 0.15f, 0.001f, 2.5f, 0,  0.3f, 5.0f, 0,   0,  60,   1,   45, 0,  0,  0,  -4 } },
    { "BASS",    "SHADOW REESE",  { 1, 1, 0,   18,  50, 0,  1,  35, 30, 0,  600,   25,  10,  0, 0.01f,  0.5f, 0.005f, 0.5f, 100, 0.15f, 0.3f, 25, 2,  40,   1,   30, 20, 0,  5,  -7 } },
    { "BASS",    "RUBBER BASS",   { 2, 1, 0,   0,   30, 0,  0,  0,  20, 0,  350,   45,  55,  0, 0.001f, 0.18f, 0.001f, 0.35f, 30, 0.12f, 5.0f, 0,  0,  0,    1,   20, 0,  0,  0,  -6 } },
    { "LEAD",    "MONARCH LEAD",  { 1, 2, 12,  6,   35, 0,  2,  30, 10, 0,  5000,  20,  15,  0, 0.005f, 0.4f, 0.004f, 0.4f, 85,  0.2f, 5.5f, 18,  1,  50,   1,   20, 15, 30, 20, -9 } },
    { "LEAD",    "SAW BLADE",     { 1, 1, 0,   10,  50, 0,  3,  45, 0,  0,  9000,  10,  0,   0, 0.01f,  0.3f, 0.004f, 0.3f, 100, 0.25f, 5.0f, 0,  0,  0,    0,   10, 20, 20, 20, -10 } },
    { "PAD",     "VIOLET PAD",    { 1, 3, 12,  8,   40, 0,  2,  40, 15, 0,  1400,  15,  25,  0, 1.2f,   2.0f, 0.9f,   2.0f, 80,  2.0f, 0.4f, 20,  2,  0,    0,   0,  60, 10, 60, -10 } },
    { "PAD",     "GLASS CHOIR",   { 3, 0, 19,  0,   35, 10, 1,  25, 0,  0,  2600,  10,  10,  0, 0.5f,   1.5f, 0.6f,   1.5f, 90,  1.8f, 4.5f, 6,   1,  0,    0,   0,  50, 10, 70, -8 } },
    { "PLUCK",   "NEON PLUCK",    { 1, 2, 12,  0,   30, 0,  1,  20, 0,  0,  500,   30,  70,  0, 0.001f, 0.22f, 0.001f, 0.3f, 0,  0.25f, 5.0f, 0,  0,  0,    0,   10, 15, 35, 30, -7 } },
    { "PLUCK",   "CRYSTAL PLUCK", { 3, 0, 24,  0,   20, 30, 0,  0,  0,  0,  3000,  10,  40,  0, 0.001f, 0.15f, 0.001f, 0.5f, 0,  0.4f, 5.0f, 0,   0,  0,    0,   0,  20, 30, 40, -5 } },
    { "BELL",    "RUNE BELL",     { 0, 0, 19,  12,  0,  55, 0,  0,  0,  0,  9000,  0,   0,   0, 0.001f, 0.5f, 0.001f, 2.8f, 0,   2.0f, 5.0f, 0,   0,  0,    0,   0,  15, 15, 55, -6 } },
    { "BRASS",   "IRON BRASS",    { 1, 1, 0,   7,   50, 0,  1,  15, 0,  0,  900,   10,  45,  0, 0.06f,  0.6f, 0.04f,  0.4f, 85,  0.2f, 5.0f, 4,   1,  0,    0,   15, 10, 0,  20, -8 } },
    { "STRINGS", "NIGHT STRINGS", { 1, 1, 12,  9,   35, 0,  2,  35, 0,  0,  3200,  5,   10,  0, 0.4f,   1.0f, 0.35f,  1.0f, 90,  0.9f, 5.0f, 5,   1,  0,    0,   0,  45, 0,  50, -10 } },
    { "FX",      "DARK SWEEP",    { 1, 2, 7,   0,   50, 0,  2,  50, 0,  15, 300,   50,  80,  0, 2.5f,   3.0f, 1.5f,   2.0f, 100, 3.0f, 0.2f, 40,  2,  0,    0,   10, 50, 30, 70, -12 } },
};

inline constexpr int numPresets = (int) (sizeof (presets) / sizeof (presets[0]));
} // namespace specter
