#include "core.h"

#include <array>
#include <chrono>
#include <iostream>
#include <limits>

namespace {
int failures = 0;
#define CHECK(x) do { if (!(x)) { std::cerr << "Check failed: " #x << " at line " << __LINE__ << '\n'; ++failures; } } while (0)

void validation_tests() {
    using namespace core;
    for (int cps = -10; cps <= 110; ++cps)
        CHECK(valid_cps(cps) == (cps >= 1 && cps <= 100));
    CHECK(!valid_cps(std::numeric_limits<int>::min()));
    CHECK(!valid_cps(std::numeric_limits<int>::max()));

    // Modifier keys and Windows keys cannot be used as the primary key.
    constexpr std::array<unsigned, 5> excluded{0x10, 0x11, 0x12, 0x5B, 0x5C};
    for (unsigned key : excluded)
        for (unsigned mods = 0; mods <= 7; ++mods) CHECK(!valid_key(key, mods));
    for (unsigned mods = 0; mods <= 7; ++mods) {
        CHECK(!valid_key(0x07, mods));
        CHECK(valid_key(0x08, mods));
        CHECK(valid_key(0xFE, mods));
        CHECK(!valid_key(0xFF, mods));
        CHECK(valid_key(0x7B, mods) == (mods != 6));
        CHECK(valid_key(0x75, mods)); // F6
    }
    CHECK(!valid_key(0x75, 8));
    CHECK(!valid_key(0x75, std::numeric_limits<unsigned>::max()));
    CHECK(!valid_key(std::numeric_limits<unsigned>::max(), 0));
}

void period_and_interval_tests() {
    using namespace core;
    using namespace std::chrono;
    auto previous = period(1);
    for (int cps = 1; cps <= 100; ++cps) {
        auto nominal = period(cps);
        CHECK(nominal > clock::duration::zero());
        CHECK(nominal <= previous);
        // The duration is truncated to the clock's resolution.
        auto actual = duration<double>(nominal).count();
        auto error = 1.0 / cps - actual;
        CHECK(error >= -1e-12 && error <= duration<double>(clock::duration{1}).count() + 1e-12);
        previous = nominal;

        auto total = clock::duration::zero();
        auto previous_interval = random_interval(cps, 750);
        for (unsigned jitter = 750; jitter <= 1250; ++jitter) {
            auto interval = random_interval(cps, jitter);
            CHECK(interval >= previous_interval);
            CHECK(interval >= nominal * 3 / 4);
            CHECK(interval <= nominal * 5 / 4);
            total += interval;
            previous_interval = interval;
        }
        // Integer duration rounding can lose less than one tick per sample.
        CHECK(total <= nominal * 501);
        CHECK(nominal * 501 - total < clock::duration{501});
    }
}

void deadline_tests() {
    using namespace core;
    using namespace std::chrono;
    const auto base = clock::time_point{};
    const auto interval = duration_cast<clock::duration>(milliseconds(40));
    const auto tick = clock::duration{1};
    CHECK(next_deadline(base, base, interval) == base + interval);
    CHECK(next_deadline(base, base + interval - tick, interval) == base + interval);
    CHECK(next_deadline(base, base + interval, interval) == base + interval * 2);
    CHECK(next_deadline(base, base + interval * 5 + tick, interval) == base + interval * 6);

    // At exactly half a nominal interval remaining, retain the deadline;
    // one tick later, rebase to avoid a compressed following interval.
    const auto threshold = base + interval / 2;
    CHECK(next_random_deadline(base, threshold - tick, interval, interval) == base + interval);
    CHECK(next_random_deadline(base, threshold, interval, interval) == base + interval);
    CHECK(next_random_deadline(base, threshold + tick, interval, interval) == threshold + tick + interval);
    CHECK(next_random_deadline(base, base + interval * 2, interval, interval) == base + interval * 3);
    const auto short_interval = interval * 3 / 4;
    CHECK(next_random_deadline(base, base, short_interval, interval) == base + short_interval);
    CHECK(next_random_deadline(base, base + interval / 2, short_interval, interval) == base + interval / 2 + short_interval);
}
}

int main() {
    validation_tests();
    period_and_interval_tests();
    deadline_tests();
    if (failures) {
        std::cerr << failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "Core scheduling and validation checks passed\n";
    return 0;
}
