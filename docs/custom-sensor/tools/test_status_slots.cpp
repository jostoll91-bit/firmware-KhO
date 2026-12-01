// PC test for src/modules/CustomSensor/StatusSlots.h
//   g++ -std=c++17 -Wall -Wextra -fsanitize=undefined,address -I src/modules/CustomSensor
//       docs/custom-sensor/tools/test_status_slots.cpp -o /tmp/test_slots && /tmp/test_slots
#include "StatusSlots.h"
#include "TimeSyncRules.h"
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

// Board clock driven by the real time rules, as in the firmware: gateway telemetry every hour.
struct Board {
    StatusSlots slots{6, 18};
    timesync::Rules rules;
    uint32_t own = 0;
    int overrides = 0, adoptions = 0, jumps = 0;

    /// One minute passes. Returns true if a status was sent. gateway = 0: no packet in this minute.
    bool minute(uint32_t ms, uint32_t gateway)
    {
        if (own)
            own += 60;
        if (gateway) {
            timesync::Decision d = rules.evaluate(gateway, own, ms, false, 1700000000);
            if (timesync::adopts(d)) {
                own = gateway;
                adoptions++;
            }
            overrides += d == timesync::Decision::OVERRIDE;
        }
        if (own && slots.largeJump(own, ms)) {
            jumps++;
            slots.forgetSent();
        }
        return own && step(slots, own);
    }
};

// The gateway time is wrong by `error` seconds at first and correct after `wrongHours`.
// Afterwards every real slot of the next 20 days must be reported exactly once.
static void wrongThenCorrected(int64_t error, int wrongHours)
{
    Board b;
    uint32_t start = utc(2026, 12, 2, 7, 30, 0);
    uint32_t minutes = wrongHours * 60 + 20 * 1440;
    uint32_t i = 0;
    for (; i < minutes && b.overrides == 0; i++) {
        uint32_t real = start + i * 60;
        bool wrong = i < (uint32_t)wrongHours * 60;
        b.minute(i * 60000, i % 60 == 0 ? (uint32_t)(real + (wrong ? error : 0)) : 0);
    }
    CHECK(b.overrides == 1);
    CHECK(i == (uint32_t)wrongHours * 60 + 2 * 60 + 1); // with the third consistent packet
    CHECK(b.own == start + (i - 1) * 60);
    int32_t lastReal = b.slots.slotAt(b.own);
    int expected = 0, got = 0;
    for (; i < minutes; i++) {
        uint32_t real = start + i * 60;
        int32_t slot = b.slots.slotAt(real);
        bool due = slot > lastReal;
        lastReal = slot;
        bool sentNow = b.minute(i * 60000, i % 60 == 0 ? real : 0);
        expected += due;
        got += sentNow;
        CHECK(sentNow == due);
    }
    CHECK(expected >= 38);
    CHECK(got == expected);
    CHECK(b.jumps == 1);
    CHECK(b.overrides == 1);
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
    // Large correction (rule 6): wrong future/past time -> correction -> every next real slot is sent
    for (int hours : {1, 30, 100})
        for (int64_t error : {2 * 86400, 5 * 86400, 4 * 3600, -2 * 86400, -5 * 86400})
            wrongThenCorrected(error, hours);

    // A single outlier must not clear the memory: jump back over the hour is still not repeated
    {
        Board b;
        uint32_t T = utc(2026, 12, 2, 18, 0, 0);
        b.minute(0, T - 60);
        CHECK(b.minute(60000, 0)); // 18:00
        CHECK(!b.minute(120000, T + 120 + 5 * 3600));
        CHECK(!b.minute(180000, T - 60)); // small correction back over 18:00
        CHECK(b.adoptions == 2 && b.overrides == 0);
        CHECK(!b.minute(240000, 0)); // 18:00 again
    }

    // After forgetSent() one duplicate is accepted
    {
        StatusSlots s(6, 18);
        uint32_t T = utc(2026, 12, 2, 18, 0, 0);
        step(s, T - 10);
        CHECK(step(s, T));
        s.forgetSent();
        CHECK(!step(s, T - 10));
        CHECK(step(s, T));
        CHECK(!step(s, T - 10));
        CHECK(!step(s, T));
    }
    // Phone time: the app sets the clock directly, the time rules are not involved
    for (int64_t error : {4 * 3600, 2 * 86400, 5 * 86400, 15 * 86400, -4 * 3600, -2 * 86400, -5 * 86400, -15 * 86400}) {
        Board b;
        uint32_t start = utc(2026, 12, 2, 7, 30, 0), i = 0, m = 15 * 1440;
        b.own = start - 60 + error;
        for (; i < m; i++)
            b.minute(i * 60000, 0); // 15 days with the wrong time
        CHECK(b.jumps == 0);
        b.own = start + i * 60 - 60; // app connects
        int32_t last = b.slots.slotAt(b.own);
        for (; i < 2 * m; i++) {
            int32_t slot = b.slots.slotAt(start + i * 60);
            bool sentNow = b.minute(i * 60000, 0);
            // i == m: a forward correction may report the current slot at once
            CHECK(i == m ? (sentNow == (error < 0)) : (sentNow == (slot > last)));
            last = slot;
        }
        CHECK(b.jumps == 1);
    }

    // Border 3 h in both directions, first time, normal running, millis() wrap
    for (int s = -1; s <= 1; s += 2) {
        uint32_t T = utc(2026, 12, 2, 18, 0, 0);
        StatusSlots a(6, 18);
        CHECK(!a.largeJump(T, 1000)); // first time
        CHECK(!a.largeJump(T + 60, 61000));
        CHECK(!a.largeJump(T + 60 + s * 10800, 61000));
        CHECK(a.largeJump(T + 60 + s * 10800 + s * 10801, 61000));
        CHECK(!a.largeJump(T + 60 + s * 10800 + s * 10801, 61000)); // only once
        StatusSlots w(6, 18);
        w.largeJump(T, UINT32_MAX - 30000);
        CHECK(!w.largeJump(T + 60, 29999)); // wrap, 60 s
        CHECK(w.largeJump(T + 60 + s * 10802, 29999));
    }
    // A long gap between two calls is elapsed time, not a jump. A clock that stood still is one.
    {
        uint32_t T = utc(2026, 12, 2, 18, 0, 0);
        StatusSlots a(6, 18), b(6, 18);
        a.largeJump(T, 1000);
        CHECK(!a.largeJump(T + 5 * 3600, 1000 + 5 * 3600000));
        b.largeJump(T, 1000);
        CHECK(b.largeJump(T, 1000 + 5 * 3600000));
    }
    // timeLost() does not hide a jump
    {
        StatusSlots s(6, 18);
        uint32_t T = utc(2026, 12, 2, 18, 0, 0);
        s.largeJump(T, 1000);
        s.timeLost();
        CHECK(s.largeJump(T + 5 * 86400, 3601000));
    }
    // Phone correction below 3 h back over the hour: memory stays, no duplicate
    {
        Board b;
        uint32_t T = utc(2026, 12, 2, 18, 0, 0);
        b.own = T - 120;
        b.minute(0, 0);
        CHECK(b.minute(60000, 0));
        b.own = T - 7200;
        int n = 0;
        for (int i = 2; i < 300; i++)
            n += b.minute(i * 60000, 0);
        CHECK(n == 0 && b.jumps == 0);
    }
    printf("%d checks, %d failed\n", total, failed);
    return failed != 0;
}
