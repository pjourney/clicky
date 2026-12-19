#pragma once
#include <chrono>
#include <cstdint>
namespace core {
inline bool valid_cps(int n) { return n >= 1 && n <= 100; }
inline bool valid_key(unsigned key, unsigned mods) {
    if (mods & ~7u) return false;
    if (key < 0x08 || key > 0xFE || key == 0x10 || key == 0x11 || key == 0x12 || key == 0x5B || key == 0x5C) return false;
    return !(key == 0x7B && mods == 6); // Ctrl+Shift+F12 reserved
}
using clock = std::chrono::steady_clock;
inline clock::duration period(int cps) { return std::chrono::duration_cast<clock::duration>(std::chrono::duration<double>(1.0 / cps)); }
inline clock::time_point next_deadline(clock::time_point previous, clock::time_point now, clock::duration interval) {
    auto next = previous + interval;
    if (next <= now) next += interval * ((now - next) / interval + 1);
    return next;
}
// A symmetric 75–125% interval distribution has the configured mean period.
inline clock::duration random_interval(int cps, unsigned permille) {
    return period(cps) * permille / 1000;
}
inline clock::time_point next_random_deadline(clock::time_point previous, clock::time_point now,
                                               clock::duration interval, clock::duration nominal) {
    auto next = previous + interval;
    // If a late wake would compress the next interval, skip that deadline.
    if (next < now + nominal / 2) next = now + interval;
    return next;
}

}
