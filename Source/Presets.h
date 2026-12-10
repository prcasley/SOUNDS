#pragma once

// Factory presets. Column order matches `presetParamIds`. Choice parameters use their index.
namespace monarch
{
inline constexpr const char* presetParamIds[] = { "power", "trim", "low", "tilt", "air", "lowcut", "glue", "gluemix", "attack",
                                                  "release", "aura", "auramode", "width", "monobass", "ceiling", "limrelease", "target" };

struct Preset
{
    const char* name;
    float values[17];
};

inline constexpr Preset presets[] = {
    //                     power trim  low   tilt  air  lcut glue  gmix atk rel aura mode width mono ceil  lrel target
    { "INIT",            { 25,   0,    0,    0,    0,   0,   20,   100, 3,  1,  10,  0,   100,  0,   -1.0f, 1,  -10 } },
    { "MIDNIGHT TRAP",   { 45,   0,    1.5f, 0.5f, 1.0f, 2,  45,   100, 3,  1,  30,  0,   112,  2,   -1.0f, 0,  -9  } },
    { "CLEAN STREAM",    { 30,   0,    0,    0.3f, 0.5f, 1,  25,   100, 3,  2,  8,   0,   100,  0,   -1.0f, 2,  -14 } },
    { "CLUB PRESSURE",   { 60,   0,    2.0f, 0,    1.5f, 2,  55,   100, 2,  0,  35,  2,   105,  2,   -0.5f, 0,  -8  } },
    { "LO-FI HAZE",      { 35,   0,    1.0f, -2.0f, -3.0f, 3, 50,  80,  2,  2,  65,  1,   90,   1,   -1.5f, 2,  -12 } },
    { "WIDE POP",        { 40,   0,    0.5f, 1.0f, 2.0f, 2,  35,   100, 3,  1,  18,  0,   130,  2,   -1.0f, 1,  -10 } },
    { "BOOM BAP GLUE",   { 40,   0,    1.5f, -0.5f, 0,   2,  70,   70,  2,  1,  40,  1,   100,  1,   -1.0f, 1,  -11 } },
    { "VOCAL FORWARD",   { 35,   0,    -1.0f, 1.5f, 2.5f, 3, 40,   100, 3,  1,  15,  0,   108,  3,   -1.0f, 1,  -11 } },
    // Instrument and bus presets: put Monarch on a single track or group.
    { "BUS DRUMS PUNCH", { 30,   0,    1.0f, 0.5f, 1.5f, 1,  60,   65,  3,  0,  35,  2,   100,  1,   -1.0f, 0,  -10 } },
    { "BUS 808 WEIGHT",  { 30,   0,    2.5f, -1.0f, -1.0f, 1, 35,  100, 2,  2,  55,  1,   60,   3,   -1.0f, 1,  -10 } },
    { "BUS VOCAL SHINE", { 25,   0,    -1.5f, 1.0f, 3.0f, 3, 45,   100, 1,  1,  12,  0,   100,  0,   -1.5f, 1,  -14 } },
    { "BUS KEYS WARM",   { 25,   0,    0.5f, -1.0f, 0.5f, 2, 30,   100, 3,  2,  30,  1,   115,  2,   -1.5f, 2,  -14 } },
    { "BUS SYNTH WIDE",  { 30,   0,    0,    1.0f, 2.0f, 2,  30,   100, 3,  1,  20,  0,   140,  2,   -1.0f, 1,  -12 } },
    { "BUS GUITAR EDGE", { 30,   0,    -0.5f, 1.0f, 1.0f, 3, 50,   80,  2,  1,  45,  1,   110,  1,   -1.0f, 1,  -12 } },
};

inline constexpr int numPresets = (int) (sizeof (presets) / sizeof (presets[0]));
} // namespace monarch
