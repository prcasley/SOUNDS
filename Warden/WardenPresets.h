#pragma once

// Channel presets, one per kind of track. Column order matches `wardenParamIds`.
namespace warden
{
inline constexpr const char* wardenParamIds[] = { "gate", "hpf", "lowgain", "lowfreq", "midgain", "midfreq", "midq", "highgain", "highfreq",
                                                  "thresh", "ratio", "catk", "crel", "makeup", "deess", "drive", "pan", "out" };
struct Preset
{
    const char* name;
    float values[18];
};

// ratio: 0 = 2:1, 1 = 4:1, 2 = 8:1, 3 = 20:1.   gate -80 = off.   hpf 20 = off.
inline constexpr Preset presets[] = {
    //                  gate  hpf  lowG  lowF  midG  midF  midQ  hiG   hiF    thr  rat atk   rel  mkup dess drv pan out
    { "INIT",         { -80,  20,  0,    100,  0,    1000, 1.0f, 0,    8000,  0,   1,  10,   120, 0,   0,   0,  0,  0 } },
    { "VOCAL LEAD",   { -55,  90,  -1.5f, 180, -2.0f, 350, 1.2f, 3.0f, 9000,  -20, 1,  5,    90,  5,   45,  8,  0,  0 } },
    { "VOCAL RAP",    { -50,  100, -1.0f, 160, 2.0f, 3000, 1.0f, 2.5f, 10000, -22, 2,  3,    70,  6,   35,  15, 0,  0 } },
    { "VOCAL ADLIB",  { -48,  160, -3.0f, 200, 1.5f, 2500, 0.8f, 4.0f, 9000,  -24, 2,  4,    80,  7,   40,  10, 0,  -3 } },
    { "KICK",         { -45,  30,  3.0f,  65,  -4.0f, 320, 1.4f, 3.0f, 4500,  -14, 1,  25,   80,  3,   0,   20, 0,  0 } },
    { "SNARE",        { -42,  90,  2.0f,  190, -2.0f, 500, 1.5f, 3.5f, 6500,  -16, 1,  12,   100, 4,   0,   15, 0,  0 } },
    { "HATS",         { -80,  300, 0,     300, -1.5f, 900, 1.0f, 2.0f, 11000, -18, 0,  8,    60,  2,   20,  0,  15, -2 } },
    { "808",          { -80,  25,  2.5f,  55,  -2.0f, 250, 1.0f, 1.0f, 3000,  -16, 1,  30,   160, 3,   0,   40, 0,  0 } },
    { "BASS",         { -80,  35,  2.0f,  80,  -2.5f, 300, 1.2f, 1.5f, 2500,  -18, 2,  20,   140, 4,   0,   20, 0,  0 } },
    { "KEYS",         { -80,  80,  -1.0f, 200, -1.5f, 400, 1.0f, 2.0f, 8000,  -18, 0,  20,   180, 2,   0,   5,  0,  0 } },
    { "GUITAR",       { -60,  90,  -1.5f, 150, 1.5f, 2400, 1.0f, 2.0f, 7000,  -18, 1,  15,   150, 3,   0,   12, 0,  0 } },
    { "PAD",          { -80,  120, -2.0f, 220, -1.0f, 500, 0.8f, 2.5f, 10000, -20, 0,  40,   300, 2,   0,   0,  0,  -2 } },
    { "DRUM BUS",     { -80,  25,  1.5f,  70,  -1.5f, 400, 1.0f, 2.0f, 9000,  -14, 1,  30,   110, 3,   0,   18, 0,  0 } },
};

inline constexpr int numPresets = (int) (sizeof (presets) / sizeof (presets[0]));
} // namespace warden
