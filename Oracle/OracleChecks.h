#pragma once
#include <juce_core/juce_core.h>
#include <array>

// What Oracle measures, and the plain-language checks it runs on those measurements.
namespace oracle
{
struct Readings
{
    float momentary = -100.0f, shortTerm = -100.0f, integrated = -100.0f; // LUFS
    float truePeak = -100.0f, truePeakMax = -100.0f;                       // dBTP
    float correlation = 1.0f, lowCorrelation = 1.0f;                       // -1..+1
    float low = -100.0f, mid = -100.0f, high = -100.0f;                    // band level relative to the whole, dB
    float dc = 0.0f;
    int clips = 0;
    float seconds = 0.0f;                                                  // of signal measured since reset
};

enum class State { waiting, ok, warn };

struct Check
{
    const char* name;
    State state = State::waiting;
    juce::String message;
};

inline constexpr float targets[] = { -14.0f, -10.0f, -8.0f };
// Where each band usually sits in a finished modern mix, relative to the whole. A guide, not a rule.
inline constexpr float typicalLow[] = { -10.0f, -1.0f }, typicalMid[] = { -12.0f, -1.5f }, typicalHigh[] = { -30.0f, -10.0f };

inline std::array<Check, 8> evaluate (const Readings& r, float target)
{
    std::array<Check, 8> c { { { "LOUDNESS" }, { "TRUE PEAK" }, { "CLIPPING" }, { "DYNAMICS" }, { "PHASE" }, { "LOW-END MONO" }, { "BALANCE" }, { "DC OFFSET" } } };
    if (r.seconds < 3.0f || r.integrated < -70.0f)
    {
        for (auto& check : c)
            check.message = "LISTENING";
        return c;
    }
    auto set = [&c] (int i, bool ok, const juce::String& good, const juce::String& bad)
    {
        c[(size_t) i].state = ok ? State::ok : State::warn;
        c[(size_t) i].message = ok ? good : bad;
    };
    const float gap = r.integrated - target;
    set (0, std::abs (gap) <= 1.5f, "ON TARGET", juce::String (std::abs (gap), 1) + (gap < 0.0f ? " dB TOO QUIET" : " dB TOO LOUD"));
    set (1, r.truePeakMax <= -1.0f, "SAFE", "OVER -1 dBTP BY " + juce::String (r.truePeakMax + 1.0f, 1) + " dB");
    set (2, r.clips == 0, "NONE", juce::String (r.clips) + " CLIPPED PEAKS");
    const float plr = r.truePeakMax - r.integrated;
    set (3, plr >= 6.0f, "BREATHING", "CRUSHED: ONLY " + juce::String (plr, 1) + " dB OF PUNCH");
    set (4, r.correlation > 0.0f, "MONO SAFE", "CANCELS IN MONO");
    set (5, r.lowCorrelation > 0.6f, "TIGHT", "BASS IS TOO WIDE");
    juce::String balance;
    if (r.low > typicalLow[1])        balance = "BASS HEAVY";
    else if (r.low < typicalLow[0])   balance = "THIN LOW END";
    else if (r.high > typicalHigh[1]) balance = "HARSH TOP";
    else if (r.high < typicalHigh[0]) balance = "DULL TOP";
    set (6, balance.isEmpty(), "TYPICAL", balance);
    set (7, std::abs (r.dc) < 0.01f, "NONE", "OFFSET PRESENT");
    return c;
}
} // namespace oracle
