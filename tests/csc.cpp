#include "Csc.h"
#include <cassert>

int main() {
    Csc c;
    c.sample(true, false, 1000);
    c.sample(false, true, 1500);
    const std::array<uint8_t, 11> expected = {3, 1,0,0,0, 0,6, 1,0, 0,4};
    assert(c.measurement() == expected);
    c.sample(false, false, 1510);
    c.sample(false, true, 1520);
    c.sample(false, false, 5000);
    assert(c.measurement() == expected); // bounce and idle keep previous event times

    c.wheelCount = 0x12345677;
    c.crankCount = 65535;
    c.sample(true, true, 64500);
    const std::array<uint8_t, 11> wrapped = {3, 0x78,0x56,0x34,0x12, 0,2, 0,0, 0,2};
    assert(c.measurement() == wrapped);
    c.sample(true, true, 65000);
    assert(c.measurement() == wrapped);
}
