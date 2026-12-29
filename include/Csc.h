#pragma once
#include "Ride.h"
#include <array>

struct Csc {
    Sensor crank, wheel;
    uint32_t wheelCount = 0;
    uint16_t crankCount = 0;

    // Count even the first accepted edge. The watch calculates rates from deltas.
    void sample(bool cadenceContact, bool wheelContact, uint32_t now) {
        const auto oldWheel = wheel.last;
        const auto oldCrank = crank.last;
        wheel.sample(wheelContact, now);
        crank.sample(cadenceContact, now);
        if (wheel.last != oldWheel) ++wheelCount;
        if (crank.last != oldCrank) ++crankCount;
    }

    std::array<uint8_t,11> measurement() const {
        std::array<uint8_t,11> bytes{};
        bytes[0] = 3; // wheel and crank fields present
        auto put = [&](int offset, uint16_t value) {
            bytes[offset] = value;
            bytes[offset+1] = value >> 8;
        };
        // Event clocks wrap every 64 seconds in units of 1/1024 s.
        put(1, wheelCount);
        put(3, wheelCount >> 16);
        put(5, (wheel.last % 64000) * 1024 / 1000);
        put(7, crankCount);
        put(9, (crank.last % 64000) * 1024 / 1000);
        return bytes;
    }
};
