// SPDX-License-Identifier: GPL-3.0-or-later
#include "operations/RateLimiter.h"

#include <QElapsedTimer>

#include <catch2/catch_test_macros.hpp>

using namespace rc::operations;

TEST_CASE("RateLimiter does not sleep when unlimited (the default)", "[RateLimiter]") {
    RateLimiter limiter;
    REQUIRE(limiter.limitBytesPerSecond() == 0);

    QElapsedTimer timer;
    timer.start();
    for (int i = 0; i < 50; ++i)
        limiter.throttle(10 * 1024 * 1024); // 500 MiB total, would take a long time if throttled
    REQUIRE(timer.elapsed() < 200);          // essentially instant
}

TEST_CASE("RateLimiter sleeps once a window's byte budget is exceeded", "[RateLimiter]") {
    RateLimiter limiter;
    limiter.setLimitBytesPerSecond(1024 * 1024); // 1 MiB/s
    REQUIRE(limiter.limitBytesPerSecond() == 1024 * 1024);

    QElapsedTimer timer;
    timer.start();
    // First call fills (and overflows) the 1 MiB/1s budget, so it must sleep out the rest
    // of that window before returning -- the whole point of the limiter.
    limiter.throttle(2 * 1024 * 1024);
    REQUIRE(timer.elapsed() >= 400); // generous lower bound: real wait is close to 1000ms
}

TEST_CASE("RateLimiter can be raised or cleared live", "[RateLimiter]") {
    RateLimiter limiter;
    limiter.setLimitBytesPerSecond(1);
    limiter.setLimitBytesPerSecond(0); // cleared before any throttle() call actually sleeps
    REQUIRE(limiter.limitBytesPerSecond() == 0);

    QElapsedTimer timer;
    timer.start();
    limiter.throttle(10 * 1024 * 1024);
    REQUIRE(timer.elapsed() < 200);
}
