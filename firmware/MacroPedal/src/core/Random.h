// The random source the Controller core takes as an input, for Pause
// variation. The board supplies one backed by its hardware RNG; tests supply
// a seeded one. Portable C++11: no Arduino dependencies.
#pragma once

#include <stdint.h>

namespace macropedal {

class RandomSource {
 public:
  // A uniformly distributed 32-bit value.
  virtual uint32_t next() = 0;

 protected:
  ~RandomSource() {}
};

// A small seeded pseudo-random generator (xorshift32). Used by tests, and by
// a Controller built without a RandomSource.
class XorShiftRandom : public RandomSource {
 public:
  explicit XorShiftRandom(uint32_t seed) : state_(seed != 0 ? seed : 1) {}

  uint32_t next() override {
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return state_;
  }

 private:
  uint32_t state_;
};

}  // namespace macropedal
