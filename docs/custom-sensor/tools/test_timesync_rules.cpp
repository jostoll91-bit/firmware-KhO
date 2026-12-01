// PC test for src/modules/CustomSensor/TimeSyncRules.h
//   g++ -std=c++17 -Wall -Wextra -fsanitize=undefined,address -I src/modules/CustomSensor
//       docs/custom-sensor/tools/test_timesync_rules.cpp -o /tmp/test_timesync && /tmp/test_timesync
#include "TimeSyncRules.h"
#include <stdio.h>
using namespace timesync;

static int failed = 0, total = 0;
#define CHECK(c)                                                                                                                 \
    do {                                                                                                                         \
        total++;                                                                                                                 \
        if (!(c)) {                                                                                                              \
            failed++;                                                                                                            \
            printf("FAIL line %d: %s\n", __LINE__, #c);                                                                          \
        }                                                                                                                        \
    } while (0)

static const uint32_t B = 1796000000, T = 1796110000, H = 3600, HMS = 3600 * 1000;

static Decision one(uint32_t t, uint32_t own, bool phone = false)
{
    Rules r;
    return r.evaluate(t, own, 1000, phone, B);
}

int main()
{
    // validity
    CHECK(one(0, 0) == Decision::INVALID);
    CHECK(one(B - 1, 0) == Decision::INVALID);
    CHECK(one(B, 0) == Decision::FIRST);
    CHECK(one((uint32_t)(B + MAX_FUTURE_SECS), 0) == Decision::FIRST);
    CHECK(one((uint32_t)(B + MAX_FUTURE_SECS + 1), 0) == Decision::INVALID);
    CHECK(Rules().evaluate(0, 0, 1, false, 0) == Decision::INVALID);

    // phone priority, 24 h border, millis wrap
    CHECK(one(T, 0, true) == Decision::PHONE_RECENT);
    CHECK(!phoneRecent(5000, 0));
    CHECK(phoneRecent(1000 + PHONE_HOLD_MS - 1, 1000));
    CHECK(!phoneRecent(1000 + PHONE_HOLD_MS, 1000));
    CHECK(phoneRecent(500, UINT32_MAX - 500));

    // 30 s and 3 h borders, both directions
    for (int s = -1; s <= 1; s += 2) {
        CHECK(one(T + s * 0, T) == Decision::KEEP);
        CHECK(one(T + s * 29, T) == Decision::KEEP);
        CHECK(one(T + s * 30, T) == Decision::CORRECT);
        CHECK(one(T + s * 10800, T) == Decision::CORRECT);
        CHECK(one(T + s * 10801, T) == Decision::OUTLIER);
    }
    CHECK(adopts(Decision::FIRST) && adopts(Decision::CORRECT) && adopts(Decision::OVERRIDE));
    CHECK(!adopts(Decision::INVALID) && !adopts(Decision::PHONE_RECENT) && !adopts(Decision::KEEP) && !adopts(Decision::OUTLIER));

    // Series of outliers: own clock runs on, gateway is 5 h ahead / behind.
    for (int s = -1; s <= 1; s += 2) {
        Rules r;
        uint32_t t = T + s * 5 * (int)H;
        CHECK(r.evaluate(t, T, 1000, false, B) == Decision::OUTLIER);
        CHECK(r.evaluate(t + H, T + H, 1000 + HMS, false, B) == Decision::OUTLIER);
        CHECK(r.evaluate(t + 2 * H, T + 2 * H, 1000 + 2 * HMS, false, B) == Decision::OVERRIDE);
        // series is finished, a new outlier starts from scratch
        CHECK(r.evaluate(t + 10 * H, T + s * 5 * (int)H + 3 * H, 1000 + 3 * HMS, false, B) == Decision::OUTLIER);
    }
    // single outlier between good ones never wins, even repeated
    {
        Rules r;
        for (uint32_t i = 0; i < 20; i++) {
            bool bad = i % 3 != 2; // two outliers, then a good one
            uint32_t own = T + i * H;
            CHECK(r.evaluate(own + (bad ? 5 * H : 0), own, i * HMS, false, B) == (bad ? Decision::OUTLIER : Decision::KEEP));
        }
    }
    // INVALID and PHONE_RECENT break the series ("consecutive")
    for (int k = 0; k < 2; k++) {
        Rules r;
        uint32_t t = T + 5 * H;
        r.evaluate(t, T, 0, false, B);
        r.evaluate(t, T, 0, false, B);
        r.evaluate(k ? t : 1, T, 0, k == 1, B);
        CHECK(r.evaluate(t, T, 0, false, B) == Decision::OUTLIER);
        CHECK(r.evaluate(t, T, 0, false, B) == Decision::OUTLIER);
        CHECK(r.evaluate(t, T, 0, false, B) == Decision::OVERRIDE);
    }
    // tolerance border +-60 s / +-61 s
    for (int s = -1; s <= 1; s += 2) {
        Rules a, b;
        uint32_t t = T + 5 * H;
        a.evaluate(t, T, 0, false, B);
        a.evaluate(t + H, T + H, HMS, false, B);
        CHECK(a.evaluate(t + 2 * H + s * 60, T + 2 * H, 2 * HMS, false, B) == Decision::OVERRIDE);
        b.evaluate(t, T, 0, false, B);
        b.evaluate(t + H, T + H, HMS, false, B);
        CHECK(b.evaluate(t + 2 * H + s * 61, T + 2 * H, 2 * HMS, false, B) == Decision::OUTLIER);
        // the inconsistent one starts a new series: two more are needed
        CHECK(b.evaluate(t + 3 * H + s * 61, T + 3 * H, 3 * HMS, false, B) == Decision::OUTLIER);
        CHECK(b.evaluate(t + 4 * H + s * 61, T + 4 * H, 4 * HMS, false, B) == Decision::OVERRIDE);
    }
    // creeping: each step within 60 s of the previous, but 80 s from the first
    {
        Rules r;
        uint32_t t = T + 5 * H;
        r.evaluate(t, T, 0, false, B);
        r.evaluate(t + H + 40, T + H, HMS, false, B);
        CHECK(r.evaluate(t + 2 * H + 80, T + 2 * H, 2 * HMS, false, B) == Decision::OUTLIER);
    }
    // frozen gateway clock (same value every hour) never wins
    {
        Rules r;
        for (uint32_t i = 0; i < 10; i++)
            CHECK(r.evaluate(T - 5 * H, T + i * H, i * HMS, false, B) == Decision::OUTLIER);
    }
    // series across the millis() wrap
    {
        Rules r;
        uint32_t t = T + 5 * H, ms = UINT32_MAX - HMS / 2;
        r.evaluate(t, T, ms, false, B);
        CHECK(r.evaluate(t + H, T + H, ms + HMS, false, B) == Decision::OUTLIER);
        CHECK(r.evaluate(t + 2 * H, T + 2 * H, ms + 2 * HMS, false, B) == Decision::OVERRIDE);
    }
    printf("%d checks, %d failed\n", total, failed);
    return failed != 0;
}
