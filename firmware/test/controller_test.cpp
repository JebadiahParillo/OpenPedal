// Pedal handling and Tap behaviour of the Controller core.
#include <string>

#include "test_framework.h"
#include "test_support.h"

using namespace macropedal;
using namespace testsupport;

namespace {

// Makes the Active Profile tap Ctrl+Shift+M (the prototype firmware's
// Shortcut) and bind nothing else, so a Tap is sent on the press.
void bindCtrlShiftMTap(Controller& controller) {
  CHECK_EQ(controller.execute(putCommand(twoProfileConfig())),
           std::string("OK"));
}

}  // namespace

TEST("A Tap bound to Ctrl+Shift+M sends it as a modifier bitmask, then a release report") {
  RecordingOutput sink;
  Controller controller(sink);
  bindCtrlShiftMTap(controller);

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
  RecordingOutput sink;
  Controller controller(sink);
  bindCtrlShiftMTap(controller);

  // Press with bounce, held, then release with bounce.
  const PedalEdge bouncyTap[] = {
      {true, 1000}, {false, 1002}, {true, 1004}, {false, 1009}, {true, 1012},
      {false, 1300}, {true, 1303}, {false, 1307}};
  play(controller, bouncyTap, 1000, 1600);

  CHECK_EQ(sink.keyboard.size(), 2u);
}

TEST("Two separate Taps each send the Shortcut and its release") {
  RecordingOutput sink;
  Controller controller(sink);
  bindCtrlShiftMTap(controller);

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
  RecordingOutput sink;
  Controller controller(sink);
  bindCtrlShiftMTap(controller);

  controller.pedalChanged(true, 1000);
  controller.tick(1000 + Controller::kShortcutHoldMs - 1);
  CHECK_EQ(sink.keyboard.size(), 1u);  // still held
  controller.tick(1000 + Controller::kShortcutHoldMs);
  CHECK_EQ(sink.keyboard.size(), 2u);  // released
  CHECK(isRelease(sink.keyboard.back()));
}

TEST("Timing keeps working when the millisecond clock wraps around") {
  RecordingOutput sink;
  Controller controller(sink);
  bindCtrlShiftMTap(controller);

  const uint32_t nearWrap = 0xFFFFFFF0u;
  controller.pedalChanged(true, nearWrap);
  controller.tick(nearWrap + 5);
  CHECK_EQ(sink.keyboard.size(), 1u);
  controller.tick(nearWrap + Controller::kShortcutHoldMs);  // wrapped past 0
  CHECK_EQ(sink.keyboard.size(), 2u);
}
