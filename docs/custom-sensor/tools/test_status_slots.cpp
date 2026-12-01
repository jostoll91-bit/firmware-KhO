// PC test for src/modules/CustomSensor/StatusSlots.h
//   g++ -std=c++17 -Wall -Wextra -fsanitize=undefined,address -I src/modules/CustomSensor
//       docs/custom-sensor/tools/test_status_slots.cpp -o /tmp/test_slots && /tmp/test_slots
#include "StatusSlots.h"
#include <initializer_list>
#include <stdio.h>
#include <stdlib.h>

static int failed = 0, total = 0;
#define CHECK(c)                                                                                                                 \
    do {                                                                                                                         \
        total++;                                                                                                                 \
        if (!(c)) {                                                                                                              \
            failed++;                                                                                                            \
            printf("FAIL line %d: %s\n", __LINE__, #c);                                                                          \
        }                                                                                                                        \
    } while (0)

// UTC seconds for a Berlin local time in winter (CET) / summer (CEST)
static uint32_t utc(int y, int m, int d, int h, int min, int s, int offs = 3600)
{
    return (uint32_t)berlintime::daysFromCivil(y, m, d) * 86400 + h * 3600 + min * 60 + s - offs;
}

static bool step(StatusSlots &s, uint32_t t)
{
    bool due = s.due(t);
    if (due)
        s.markSent();
    return due;
}

int main()
{
    const int hours[] = {6, 18};

    // Backward jumps exactly over 06:00 and 18:00, winter and summer time, different sizes
    for (int h : hours)
        for (int summer = 0; summer <= 1; summer++)
            for (int back : {1, 2, 5, 30, 59, 60, 3600, 10800}) {
                uint32_t T = summer ? utc(2026, 7, 10, h, 0, 0, 7200) : utc(2026, 12, 2, h, 0, 0);
                StatusSlots s(6, 18);
                CHECK(!step(s, T - 11000)); // time becomes valid: no message
                CHECK(!step(s, T - 1));
                CHECK(step(s, T));         // exactly at the full hour: sent
                CHECK(!step(s, T - back)); // jump back over the hour
                CHECK(!step(s, T - 1));
                CHECK(!step(s, T)); // passes the hour again: no second message
                CHECK(!step(s, T + 60));
                CHECK(step(s, T + 12 * 3600)); // next slot still works
            }

    // Many jumps back and forth: exactly one message
    for (int h : hours) {
        StatusSlots s(6, 18);
        uint32_t T = utc(2026, 12, 2, h, 0, 0);
        step(s, T - 100);
        int n = 0;
        for (int i = 0; i < 1000; i++)
            n += step(s, (i & 1) ? T + i % 50 : T - 1 - i % 50);
        CHECK(n == 1);
    }

    // Time lost and valid again before the hour: still no second message
    {
        StatusSlots s(6, 18);
        uint32_t T = utc(2026, 12, 2, 18, 0, 0);
        step(s, T - 60);
        CHECK(step(s, T));
        s.timeLost();
        CHECK(!step(s, T - 10));
        CHECK(!step(s, T));
    }

    // First time after the hour, then back: that slot was never sent, so it may be sent (once)
    {
        StatusSlots s(6, 18);
        uint32_t T = utc(2026, 12, 2, 18, 0, 0);
        CHECK(!step(s, T + 10));
        CHECK(!step(s, T - 10));
        CHECK(step(s, T));
        CHECK(!step(s, T - 10));
        CHECK(!step(s, T));
    }

    // Not sent (markSent not called): does not count as sent
    {
        StatusSlots s(6, 18);
        uint32_t T = utc(2026, 12, 2, 6, 0, 0);
        s.due(T - 10);
        CHECK(s.due(T));
        CHECK(!s.due(T + 10));
        CHECK(!s.due(T - 10));
        CHECK(s.due(T));
    }

    // Wrong time 100 days ahead sends one slot, after the correction the real slots are reported
    {
        StatusSlots s(6, 18);
        uint32_t T = utc(2026, 12, 2, 6, 0, 0);
        step(s, T - 60);
        CHECK(step(s, T + 100 * 86400));
        CHECK(!step(s, T - 60));
        CHECK(step(s, T));
        CHECK(step(s, T + 12 * 3600));
    }

    // 14 days in steps of 60 s, then back by 14 days and once more: no slot twice
    {
        StatusSlots s(6, 18);
        uint32_t T = utc(2026, 12, 2, 0, 0, 0);
        int n = 0;
        for (int i = 0; i < 14 * 1440; i++)
            n += step(s, T + i * 60);
        CHECK(n == 28);
        for (int i = 0; i < 14 * 1440; i++)
            n += step(s, T + i * 60);
        CHECK(n == 28);
    }

    // Normal operation over a full year in 60 s steps incl. both DST changes: exactly two per day
    {
        StatusSlots s(6, 18);
        uint32_t T = utc(2026, 1, 1, 0, 0, 0);
        int n = 0;
        for (uint32_t i = 0; i < 365u * 1440; i++)
            n += step(s, T + i * 60);
        CHECK(n == 730);
    }

    // Random walk around the hours: never twice while within the memory
    {
        StatusSlots s(6, 18);
        srand(1);
        uint32_t base = utc(2026, 12, 2, 6, 0, 0), seen[20] = {0};
        for (int i = 0; i < 200000; i++) {
            int k = rand() % 20;
            uint32_t t = base + k * 43200 + rand() % 121 - 60;
            if (step(s, t)) {
                int32_t idx = s.slotAt(t) - s.slotAt(base);
                if (idx >= 0 && idx < 20)
                    seen[idx]++;
                else
                    CHECK(idx == -1);
            }
        }
        for (uint32_t c : seen)
            CHECK(c <= 1);
    }
    printf("%d checks, %d failed\n", total, failed);
    return failed != 0;
}
