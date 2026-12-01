#pragma once

// Daily status schedule (two fixed hours, Europe/Berlin) that never reports a slot twice.
// Header-only and free of firmware dependencies, so it can be tested on a PC
// (docs/custom-sensor/tools/test_status_slots.cpp).

#include "BerlinTime.h"
#include <stdint.h>

class StatusSlots
{
  public:
    static constexpr uint8_t MEMORY = 32; // remembered sent slots, 16 days at two per day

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

    bool wasSent(int32_t slot) const
    {
        for (int32_t s : sent)
            if (s == slot)
                return true;
        return false;
    }
};
