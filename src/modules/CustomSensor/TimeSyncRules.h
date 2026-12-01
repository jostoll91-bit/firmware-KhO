#pragma once

// Decision rules for taking over the clock from a trusted node's telemetry.
// Header-only and free of firmware dependencies, so it can be tested on a PC
// (docs/custom-sensor/tools/test_timesync_rules.cpp).

#include <stdint.h>

namespace timesync
{

constexpr uint32_t MAX_DIFF_SECS = 3 * 3600UL; // larger deviations are outliers
constexpr uint32_t MIN_DIFF_SECS = 30;         // smaller deviations leave the clock alone
constexpr uint32_t CONSISTENT_SECS = 60;       // tolerance between consecutive outliers
constexpr uint8_t CONSISTENT_COUNT = 3;        // this many consistent outliers win
constexpr uint32_t PHONE_HOLD_MS = 24 * 3600 * 1000UL;
constexpr uint64_t MAX_FUTURE_SECS = 40ULL * 365 * 86400; // after the build date

enum class Decision : uint8_t { INVALID, PHONE_RECENT, FIRST, CORRECT, KEEP, OUTLIER, OVERRIDE };

inline const char *name(Decision d)
{
    switch (d) {
    case Decision::INVALID:
        return "INVALID";
    case Decision::PHONE_RECENT:
        return "PHONE_RECENT";
    case Decision::FIRST:
        return "FIRST";
    case Decision::CORRECT:
        return "CORRECT";
    case Decision::KEEP:
        return "KEEP";
    case Decision::OUTLIER:
        return "OUTLIER";
    case Decision::OVERRIDE:
        return "OVERRIDE";
    }
    return "?";
}

/// True if the clock shall be set.
inline bool adopts(Decision d)
{
    return d == Decision::FIRST || d == Decision::CORRECT || d == Decision::OVERRIDE;
}

/// True if phone/NTP/GPS time was set within the last 24 h. lastSetMs == 0 means never.
inline bool phoneRecent(uint32_t nowMs, uint32_t lastSetMs)
{
    return lastSetMs != 0 && (uint32_t)(nowMs - lastSetMs) < PHONE_HOLD_MS;
}

inline uint32_t absDiff(int64_t a, int64_t b)
{
    uint64_t d = a > b ? a - b : b - a;
    return d > UINT32_MAX ? UINT32_MAX : (uint32_t)d;
}

class Rules
{
  public:
    /// t: received time, own: own time (0 = none), both UTC seconds. buildEpoch: 0 = unknown.
    Decision evaluate(uint32_t t, uint32_t own, uint32_t nowMs, bool phoneIsRecent, uint32_t buildEpoch)
    {
        if (t == 0 || t < buildEpoch || (buildEpoch && t > buildEpoch + MAX_FUTURE_SECS))
            return reset(Decision::INVALID);
        if (phoneIsRecent)
            return reset(Decision::PHONE_RECENT);
        if (own == 0)
            return reset(Decision::FIRST);

        uint32_t diff = absDiff(t, own);
        if (diff < MIN_DIFF_SECS)
            return reset(Decision::KEEP);
        if (diff <= MAX_DIFF_SECS)
            return reset(Decision::CORRECT);

        // Outlier: must agree with the first and with the previous one of the series.
        if (count > 0 && consistent(t, nowMs, firstT, firstMs) && consistent(t, nowMs, prevT, prevMs)) {
            count++;
        } else {
            count = 1; // start a new series with this one
            firstT = t;
            firstMs = nowMs;
        }
        prevT = t;
        prevMs = nowMs;
        if (count >= CONSISTENT_COUNT)
            return reset(Decision::OVERRIDE);
        return Decision::OUTLIER;
    }

  private:
    uint8_t count = 0; // length of the current series of consistent outliers
    uint32_t firstT = 0, firstMs = 0;
    uint32_t prevT = 0, prevMs = 0;

    /// Unsigned subtraction keeps this correct across the millis() wrap after ~49 days.
    static bool consistent(uint32_t t, uint32_t nowMs, uint32_t refT, uint32_t refMs)
    {
        return absDiff(t, (int64_t)refT + (uint32_t)(nowMs - refMs) / 1000) <= CONSISTENT_SECS;
    }

    Decision reset(Decision d)
    {
        count = 0;
        return d;
    }
};

} // namespace timesync
