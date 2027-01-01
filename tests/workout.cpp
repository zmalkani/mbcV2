#include "Workout.h"
#include <cassert>
#include <cmath>

int main() {
    History h;
    for (unsigned i = 1; i <= 300; ++i) {
        h.append({uint16_t(i), uint16_t(2 * i)});
        assert(h.count < 120 && h.count + h.origin == i);
        if (i == 120 || i == 180 || i == 300) {
            assert(h.count == 60);
            for (unsigned j = 0; j < 60; ++j) {
                assert(h.points[j].crank == i - 59 + j);
                assert(h.points[j].wheel == 2 * (i - 59 + j));
            }
        }
    }
    Workout w;
    w.goal = Goal::Time;
    w.target = 120;
    w.sample(true, true, 100);
    w.sample(false, false, 150);
    w.sample(false, true, 600);
    w.sample(false, false, 650);
    w.startStop(1000);
    assert(w.ride.meters == 0);
    for (unsigned t = 10; t <= 120000; t += 10) {
        if (t == 30010) {
            w.ride.togglePause(31000);
            w.sample(true, true, 35000);
            assert(w.ride.elapsed == 30000 && w.history.count == 30);
            w.ride.togglePause(41000);
        }
        w.sample(t % 1000 == 0, t % 500 == 0, 1000 + t + (t > 30000 ? 10000 : 0));
    }
    assert(w.finished && w.ride.elapsed == 120000 && w.history.count == 60);
    assert(w.avgCadence() == 60 && std::abs(w.avgSpeed() - (Ride::circumference * 7.2f)) < .001);
    w.sample(false, false, 145000);
    assert(w.ride.elapsed == 120000);
    w.startStop(146000);
    assert(!w.finished && !w.history.count && !w.ride.meters && !w.turns);
    w.goal = Goal::Distance;
    w.target = 5;
    w.startStop(147000);
    for (unsigned i = 1; i <= 3; ++i) {
        w.sample(false, false, 147000 + i * 500 - 100);
        w.sample(false, true, 147000 + i * 500);
        assert(w.finished == (i == 3));
    }
    assert(w.ride.elapsed == 1500);
    Workout timed;
    timed.goal = Goal::Time;
    timed.target = 1;
    timed.startStop(500);
    timed.sample(true, true, 1505);
    assert(timed.finished && timed.ride.elapsed == 1000 && !timed.turns);
}
