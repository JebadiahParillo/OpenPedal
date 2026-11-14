#include <stddef.h>

#include <vector>

#include "../MacroPedal/src/core/Controller.h"
#include "test_framework.h"

using namespace macropedal;

namespace {

// Records every report the Controller sends, in order.
struct RecordingSink : ReportSink {
  std::vector<KeyboardReport> keyboard;
  void sendKeyboardReport(const KeyboardReport& report) override {
    keyboard.push_back(report);
  }
};

const Shortcut kCtrlShiftM = {kModLeftCtrl | kModLeftShift, kKeyM};

bool isRelease(const KeyboardReport& report) {
  if (report.modifiers != 0) return false;
  for (uint8_t key : report.keys)
    if (key != 0) return false;
  return true;
}

struct PedalEdge {
  bool down;
  uint32_t atMs;
};

// Drives the Controller like the board adapter does: time only moves forward,
// the core is ticked every millisecond, and each edge arrives at its time.
template <size_t N>
void play(Controller& controller, const PedalEdge (&edges)[N], uint32_t startMs,
          uint32_t endMs) {
  size_t next = 0;
  for (uint32_t t = startMs; t <= endMs; ++t) {
    while (next < N && edges[next].atMs == t) {
      controller.pedalChanged(edges[next].down, t);
      ++next;
    }
    controller.tick(t);
  }
}

}  // namespace

TEST("Tap sends Ctrl+Shift+M as a modifier bitmask, then a release report") {
  RecordingSink sink;
  Controller controller(sink, kCtrlShiftM);

  const PedalEdge tap[] = {{true, 1000}, {false, 1080}};
  play(controller, tap, 1000, 1500);

  CHECK_EQ(sink.keyboard.size(), 2u);
  if (sink.keyboard.size() != 2) return;
  const KeyboardReport& press = sink.keyboard[0];
  // Regression: the old firmware OR-ed the Ctrl and Shift key codes
  // (0xE0 | 0xE1 = 0xE1, i.e. Shift alone). The modifier byte must be the
  // HID bitmask Ctrl (bit 0) + Shift (bit 1) = 0x03.
  CHECK_EQ(press.modifiers, 0x03);
  CHECK_EQ(press.keys[0], 0x10);  // HID usage for 'M'
  for (int i = 1; i < 6; ++i) CHECK_EQ(press.keys[i], 0);
  CHECK(isRelease(sink.keyboard[1]));
}

TEST("Contact bounce during one Tap sends the Shortcut only once") {
  RecordingSink sink;
  Controller controller(sink, kCtrlShiftM);

  // Press with bounce, held, then release with bounce.
  const PedalEdge bouncyTap[] = {
      {true, 1000}, {false, 1002}, {true, 1004}, {false, 1009}, {true, 1012},
      {false, 1300}, {true, 1303}, {false, 1307}};
  play(controller, bouncyTap, 1000, 1600);

  CHECK_EQ(sink.keyboard.size(), 2u);
}

TEST("Two separate Taps each send the Shortcut and its release") {
  RecordingSink sink;
  Controller controller(sink, kCtrlShiftM);

  const PedalEdge twoTaps[] = {
      {true, 1000}, {false, 1100}, {true, 1300}, {false, 1400}};
  play(controller, twoTaps, 1000, 1600);

  CHECK_EQ(sink.keyboard.size(), 4u);
  if (sink.keyboard.size() != 4) return;
  CHECK_EQ(sink.keyboard[0].keys[0], kKeyM);
  CHECK(isRelease(sink.keyboard[1]));
  CHECK_EQ(sink.keyboard[2].keys[0], kKeyM);
  CHECK(isRelease(sink.keyboard[3]));
}

TEST("The Shortcut's keys stay down long enough for a game to see them") {
  RecordingSink sink;
  Controller controller(sink, kCtrlShiftM);

  controller.pedalChanged(true, 1000);
  controller.tick(1000 + Controller::kShortcutHoldMs - 1);
  CHECK_EQ(sink.keyboard.size(), 1u);  // still held
  controller.tick(1000 + Controller::kShortcutHoldMs);
  CHECK_EQ(sink.keyboard.size(), 2u);  // released
  CHECK(isRelease(sink.keyboard.back()));
}

TEST("Timing keeps working when the millisecond clock wraps around") {
  RecordingSink sink;
  Controller controller(sink, kCtrlShiftM);

  const uint32_t nearWrap = 0xFFFFFFF0u;
  controller.pedalChanged(true, nearWrap);
  controller.tick(nearWrap + 5);
  CHECK_EQ(sink.keyboard.size(), 1u);
  controller.tick(nearWrap + Controller::kShortcutHoldMs);  // wrapped past 0
  CHECK_EQ(sink.keyboard.size(), 2u);
}

int main() { return testing::runAll(); }
