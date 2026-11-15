// Battery level for the Controller core. Portable C++11; the board measures
// the battery voltage and the core turns it into a percentage.
#pragma once

#include <stdint.h>

namespace macropedal {

// Charge of a single-cell LiPo, in percent (0 to 100), from its voltage in
// millivolts. Follows a typical resting discharge curve, interpolating
// between points and clamping outside 3.3 V to 4.2 V. Never decreases as the
// voltage rises.
uint8_t batteryPercent(uint16_t millivolts);

}  // namespace macropedal
