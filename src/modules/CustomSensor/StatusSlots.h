#pragma once

// Daily status schedule (two fixed hours, Europe/Berlin) that never reports a slot twice.
// Header-only and free of firmware dependencies, so it can be tested on a PC
// (docs/custom-sensor/tools/test_status_slots.cpp).

#include "BerlinTime.h"
#include "TimeSyncRules.h"
#include <stdint.h>

class StatusSlots
{
  public:
    static constexpr uint8_t MEMORY = 32; // remembered sent slots, 16 days at two per day

    static constexpr int64_t LARGE_JUMP_SECS = timesync::MAX_DIFF_SECS;

    StatusSlots(uint32_t hourA, uint32_t hourB) : hourA(hourA), hourB(hourB) {}

    /// Index of the last passed status time, two per day (= date plus A/B).
    int32_t slotAt(uint32_t utc) const
    {
        uint32_t local = utc + berlintime::berlinOffsetSecs(utc);
        int32_t day = (int32_t)(local / 86400);
        uint32_t sec = local % 86400;
        if (sec >= hourB * 3600UL)
            return day * 2 + 1;
        if (sec >= hourA * 3600UL)
            return day * 2;
        return (day - 1) * 2 + 1;
    }

    /// The time is not valid (any more). Sent slots stay remembered.
    void timeLost() { lastSlot = -1; }

    /// True if a status has to be sent now. Call markSent() if it was sent.
    /// The first call with a valid time only remembers the position (no catching up on missed
    /// times), a clock that jumped back is followed silently.
    bool due(uint32_t utc)
    {
        int32_t slot = slotAt(utc);
        bool passed = lastSlot != -1 && slot > lastSlot;
        lastSlot = slot;
        return passed && !wasSent(slot);
    }

    /// True if the clock was set by more than LARGE_JUMP_SECS since the last call, compared with the
    /// time that really passed (rounding: +-1 s). The first time after boot is not a jump.
    /// Call it at least every few days, unsigned subtraction handles the millis() wrap.
    bool largeJump(uint32_t utc, uint32_t nowMs)
    {
        int64_t diff = (int64_t)utc - ((int64_t)refUtc + (uint32_t)(nowMs - refMs) / 1000);
        bool jump = refUtc != 0 && (diff > LARGE_JUMP_SECS || diff < -LARGE_JUMP_SECS);
        refUtc = utc;
        refMs = nowMs;
        return jump;
    }

    /// Forget all sent slots, for a large clock correction: rather one duplicate than silent slots.
    void forgetSent()
    {
        for (int32_t &s : sent)
            s = 0;
    }

    /// Remember the current slot as sent.
    void markSent()
    {
        sent[next] = lastSlot;
        next = (next + 1) % MEMORY;
    }

  private:
    const uint32_t hourA, hourB;
    int32_t lastSlot = -1;      // last passed slot, -1 = no valid time (yet)
    int32_t sent[MEMORY] = {0}; // ring of sent slots. Exact slots instead of a maximum: after a wrong
                                // time in the future, the real slots must still be reported.
    uint8_t next = 0;

    uint32_t refUtc = 0; // time at the last largeJump() call, 0 = none yet
    uint32_t refMs = 0;  // millis() at that call

    bool wasSent(int32_t slot) const
    {
        for (int32_t s : sent)
            if (s == slot)
                return true;
        return false;
    }
};
