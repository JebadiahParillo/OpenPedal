#include "Battery.h"

namespace macropedal {

namespace {

struct CurvePoint {
  uint16_t millivolts;
  uint8_t percent;
};

// A typical single-cell LiPo at rest, from empty to full.
const CurvePoint kCurve[] = {
    {3300, 0},  {3610, 5},  {3690, 10}, {3730, 20}, {3770, 30},
    {3800, 40}, {3840, 50}, {3870, 60}, {3950, 70}, {4020, 80},
    {4080, 90}, {4200, 100}};
const unsigned kCurvePoints = sizeof(kCurve) / sizeof(kCurve[0]);

}  // namespace

uint8_t batteryPercent(uint16_t millivolts) {
  if (millivolts <= kCurve[0].millivolts) return kCurve[0].percent;
  for (unsigned i = 1; i < kCurvePoints; ++i) {
    const CurvePoint& high = kCurve[i];
    if (millivolts > high.millivolts) continue;
    const CurvePoint& low = kCurve[i - 1];
    const uint32_t span = high.millivolts - low.millivolts;
    const uint32_t into = millivolts - low.millivolts;
    return static_cast<uint8_t>(low.percent +
                                (high.percent - low.percent) * into / span);
  }
  return kCurve[kCurvePoints - 1].percent;
}

}  // namespace macropedal
