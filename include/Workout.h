#pragma once
#include "Ride.h"
#include <string.h>

enum class Goal { Free, Time, Distance };

struct History {
    struct Point {
        uint16_t crank, wheel;
    };
    Point points[120]{};
    unsigned count = 0, origin = 0;

    void append(Point p) {
        points[count++] = p;
        if (count == 120) {
            memmove(points, points + 60, 60 * sizeof(Point));
            count = 60;
            origin += 60;
        }
    }
};

struct Workout {
    Ride ride;
    History history;
    Goal goal = Goal::Free;
    uint32_t target = 0; // seconds or meters
    bool finished = false;
    float baseline = 0;
    uint32_t turns = 0;

    float distance() const { return ride.meters - baseline; }
    float avgSpeed() const { return ride.elapsed ? distance() * 3600 / ride.elapsed : 0; }
    float avgCadence() const { return ride.elapsed ? turns * 60000.f / ride.elapsed : 0; }

    void finish() {
        finished = true;
        ride.running = ride.paused = false;
    }

    void reset() {
        ride.meters = baseline = 0;
        ride.elapsed = turns = 0;
        history.count = history.origin = 0;
        finished = false;
    }

    void startStop(uint32_t now) {
        if (finished) {
            reset();
        } else if (ride.running) {
            finish();
        } else {
            if (goal != Goal::Free)
                ride.meters = 0;
            baseline = ride.meters;
            ride.toggleRun(now);
        }
    }

    void sample(bool crank, bool wheel, uint32_t now) {
        if (finished || ride.paused)
            return;
        const auto previous = ride.crank.last;
        const bool expired =
            ride.running && goal == Goal::Time && now - ride.start >= target * 1000;
        if (expired && now - ride.start > target * 1000) {
            ride.elapsed = target * 1000;
        } else {
            ride.sample(crank, wheel, now);
        }
        if (!ride.running)
            return;
        if (ride.crank.last != previous)
            ++turns;
        if (ride.elapsed / 1000 > history.origin + history.count)
            history.append({ride.crank.rpm, ride.wheel.rpm});
        if (expired || (goal == Goal::Distance && distance() >= target))
            finish();
    }
};
