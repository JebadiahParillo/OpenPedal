// Millisecond time helpers for the Controller core. Time is always passed in
// by the caller; nothing here reads a clock.
#pragma once

#include <stdint.h>

namespace macropedal {

// True once nowMs has reached targetMs, robust to the millisecond counter
// wrapping around (valid while the two are within ~24 days of each other).
inline bool reached(uint32_t nowMs, uint32_t targetMs) {
  return static_cast<int32_t>(nowMs - targetMs) >= 0;
}

// True once at least durationMs has passed since sinceMs. For long spans
// like the Idle Timeout: valid for any duration up to the counter's ~49-day
// wrap, where reached() on a computed deadline is limited to ~24 days.
inline bool elapsed(uint32_t nowMs, uint32_t sinceMs, uint32_t durationMs) {
  return nowMs - sinceMs >= durationMs;
}

}  // namespace macropedal
