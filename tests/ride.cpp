#include "Ride.h"
#include <cassert>
#include <cmath>

int main() {
    Ride r;
    r.sample(true, true, 100);
    assert(!r.meters && !r.crank.rpm);
    r.sample(false, false, 110);
    r.sample(true, true, 120);
    r.sample(false, false, 130);
    r.sample(false, true, 600);
    r.sample(false, false, 610);
    r.sample(true, true, 1100);
    assert(r.crank.rpm == 60 && r.wheel.rpm == 120);
    assert(std::abs(r.kmh() - (Ride::circumference * 7.2f)) < 0.001f);
    assert(r.meters == (2 * Ride::circumference) && !r.elapsed);
    r.toggleRun(1110);
    r.sample(true, true, 1200);
    assert(r.meters == (2 * Ride::circumference));
    r.togglePause(2110);
    r.sample(false, false, 5000);
    r.sample(true, true, 5500);
    assert(r.elapsed == 1000 && r.crank.rpm == 60 && r.meters == (2 * Ride::circumference));
    r.togglePause(6000);
    r.sample(false, false, 6500);
    assert(!r.crank.rpm && !r.wheel.rpm && r.elapsed == 1500);
    r.toggleRun(6600);
    assert(!r.running && !r.elapsed && !r.meters);
    r.sample(false, true, 6700);
    assert(r.meters == Ride::circumference);
    r.sample(false, false, 9200);
    assert(r.wheel.rpm == 10);
    r.sample(false, false, 9201);
    assert(!r.wheel.rpm);
}
