#pragma once
#include <stdint.h>

// Port of MBC_V7_328P.ino. Times are unsigned milliseconds.
struct Sensor {
    bool closed = false;
    uint32_t last = 0;
    uint16_t rpm = 0;

    bool sample(bool contact, uint32_t now) {
        const bool edge = contact && !closed;
        closed = contact;
        const uint32_t interval = now - last;
        if (edge && interval > 20) {
            const bool measured = last != 0;
            if (measured) rpm = 60000 / interval;
            last = now;
            return measured;
        }
        if (interval > 2500) rpm = 0;
        return false;
    }
};

struct Ride {
    static constexpr float circumference = 2.136f;
    Sensor crank, wheel;
    float meters = 0;
    bool running = false, paused = false;
    uint32_t start = 0, elapsed = 0;

    float kmh() const { return wheel.rpm * circumference * 60 / 1000; }

    void toggleRun(uint32_t now) {
        running = !running;
        paused = false;
        start = now;
        elapsed = 0;
        if (!running) meters = 0; // V7 retains both sensors' pulse history.
    }

    void togglePause(uint32_t now) {
        if (!running) return;
        paused = !paused;
        if (paused) elapsed = now - start;
        else start = now - elapsed;
    }

    void sample(bool cadenceContact, bool wheelContact, uint32_t now) {
        if (paused) return;
        if (running) elapsed = now - start;
        crank.sample(cadenceContact, now);
        if (wheel.sample(wheelContact, now)) meters += circumference;
    }
};
