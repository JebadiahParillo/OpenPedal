// Power behaviour of the Controller core: the Idle Timeout leading to a Sleep
// request, the dropped wake press, and battery level reporting.
#include "test_framework.h"
#include "test_support.h"

#include "Battery.h"

using namespace macropedal;
using namespace testsupport;

namespace {

const uint32_t kDefaultIdleMs = Settings().idleTimeoutMs;

Config configWithIdleTimeout(uint32_t idleTimeoutMs) {
  Config config = twoProfileConfig();
  config.settings.idleTimeoutMs = idleTimeoutMs;
  return config;
}

// Ticks every millisecond from startMs to endMs, stopping early at the first
// Sleep request. Returns the time of that request, or 0 if there was none.
uint32_t tickUntilSleep(Controller& controller, RecordingOutput& sink,
                        uint32_t startMs, uint32_t endMs) {
  const size_t before = sink.sleepRequests;
  for (uint32_t t = startMs; t <= endMs; ++t) {
    controller.tick(t);
    if (sink.sleepRequests != before) return t;
  }
  return 0;
}

}  // namespace

TEST("Sleep is requested exactly at the Idle Timeout after start") {
  RecordingOutput sink;
  Controller controller(sink);
  controller.start(false, 1000);

  CHECK_EQ(tickUntilSleep(controller, sink, 1000, 1000 + kDefaultIdleMs),
           1000 + kDefaultIdleMs);
  CHECK_EQ(sink.sleepRequests, 1u);
}

TEST("Without start, the Idle Timeout counts from the first tick") {
  RecordingOutput sink;
  Controller controller(sink);
  CHECK_EQ(tickUntilSleep(controller, sink, 500, 500 + kDefaultIdleMs),
           500 + kDefaultIdleMs);
}

TEST("A press resets the Idle Timeout, counted from its release") {
  RecordingOutput sink;
  Controller controller(sink);
  controller.start(false, 0);

  // Tap at 60 s; the release is at 60.08 s.
  const PedalEdge tap[] = {{true, 60000}, {false, 60080}};
  play(controller, tap, 0, 60100);
  CHECK(sink.sleepRequests == 0);
  CHECK_EQ(tickUntilSleep(controller, sink, 60101, 60080 + kDefaultIdleMs),
           60080 + kDefaultIdleMs);
}

TEST("Sleep is never requested while the Pedal is held down") {
  RecordingOutput sink;
  Controller controller(sink);
  controller.execute(putCommand(configWithIdleTimeout(5000)));
  controller.start(false, 0);

  controller.pedalChanged(true, 1000);
  CHECK_EQ(tickUntilSleep(controller, sink, 1000, 20000), 0u);
  controller.pedalChanged(false, 20000);
  CHECK_EQ(tickUntilSleep(controller, sink, 20000, 30000), 25000u);
}

TEST("The Idle Timeout setting is honoured, including a change by PUT CONFIG") {
  RecordingOutput sink;
  Controller controller(sink);
  controller.start(false, 0);

  CHECK_EQ(controller.execute(putCommand(configWithIdleTimeout(2000))),
           std::string("OK"));
  CHECK_EQ(tickUntilSleep(controller, sink, 0, 10000), 2000u);
}

TEST("An Idle Timeout of 0 means the Controller never Sleeps") {
  RecordingOutput sink;
  Controller controller(sink);
  controller.execute(putCommand(configWithIdleTimeout(0)));
  controller.start(false, 0);
  CHECK_EQ(tickUntilSleep(controller, sink, 0, 2 * kDefaultIdleMs), 0u);
}

TEST("Sleep waits for a pending Shortcut release to be sent") {
  RecordingOutput sink;
  Controller controller(sink);
  controller.execute(putCommand(configWithIdleTimeout(5)));
  controller.start(false, 0);

  // A quick Tap released just after the debounce lockout. The Shortcut's
  // release report is due at 140 ms, after the 5 ms Idle Timeout from the
  // Pedal's release (136 ms) has passed.
  const PedalEdge tap[] = {{true, 100}, {false, 131}};
  play(controller, tap, 100, 131);
  CHECK_EQ(tickUntilSleep(controller, sink, 132, 1000),
           100 + Controller::kShortcutHoldMs);
  CHECK_EQ(sink.keyboard.size(), 2u);
  if (sink.keyboard.size() == 2) CHECK(isRelease(sink.keyboard[1]));
}

TEST("Sleep waits for an undecided Gesture's Multi-press Window to close") {
  RecordingOutput sink;
  Controller controller(sink);
  Config config = configWithIdleTimeout(10);
  config.profiles[0].actions[kDoublePress] = shortcutAction(0, kKeyEnter);
  controller.execute(putCommand(config));
  controller.start(false, 0);

  // One Tap: decided as a Tap when the window closes 300 ms after the
  // release, then its Shortcut is released 40 ms later.
  const PedalEdge tap[] = {{true, 100}, {false, 180}};
  play(controller, tap, 100, 180);
  CHECK_EQ(tickUntilSleep(controller, sink, 181, 2000),
           180 + Controller::kDefaultMultiPressWindowMs +
               Controller::kShortcutHoldMs);
  CHECK_EQ(sink.keyboard.size(), 2u);
}

TEST("A declined Sleep request is repeated until the board accepts it") {
  RecordingOutput sink;
  sink.declineSleep = true;
  Controller controller(sink);
  controller.execute(putCommand(configWithIdleTimeout(1000)));
  controller.start(false, 0);

  for (uint32_t t = 0; t <= 1002; ++t) controller.tick(t);
  CHECK_EQ(sink.sleepRequests, 3u);  // at 1000, 1001 and 1002

  sink.declineSleep = false;
  controller.tick(1003);
  controller.tick(1004);
  CHECK_EQ(sink.sleepRequests, 4u);  // accepted at 1003, then no more
}

TEST("The press that wakes the Controller from Sleep sends nothing") {
  RecordingOutput sink;
  Controller controller(sink);
  controller.execute(putCommand(twoProfileConfig()));
  // Waking from Sleep restarts the Controller with the Pedal still down.
  controller.start(true, 0);

  const PedalEdge release[] = {{false, 150}};
  play(controller, release, 0, 1000);
  CHECK(sink.keyboard.empty());
}

TEST("The press that wakes the Controller is not sent late, even with a Long Press bound") {
  RecordingOutput sink;
  Controller controller(sink);
  Config config = twoProfileConfig();
  config.profiles[0].actions[kLongPress] = shortcutAction(0, kKeyEnter);
  controller.execute(putCommand(config));
  controller.start(true, 0);

  // Held past the Long Press threshold, then released.
  const PedalEdge release[] = {{false, 900}};
  play(controller, release, 0, 2000);
  CHECK(sink.keyboard.empty());
}

TEST("After the wake press is released, the next press works normally") {
  RecordingOutput sink;
  Controller controller(sink);
  controller.execute(putCommand(twoProfileConfig()));
  controller.start(true, 0);

  const PedalEdge edges[] = {{false, 100}, {true, 400}, {false, 480}};
  play(controller, edges, 0, 800);
  CHECK_EQ(sink.keyboard.size(), 2u);
  if (!sink.keyboard.empty()) CHECK_EQ(sink.keyboard[0].keys[0], kKeyM);
}

TEST("Bounce on the wake press's release is not a new press") {
  RecordingOutput sink;
  Controller controller(sink);
  controller.execute(putCommand(twoProfileConfig()));
  controller.start(true, 0);

  const PedalEdge edges[] = {{false, 100}, {true, 103}, {false, 106}};
  play(controller, edges, 0, 800);
  CHECK(sink.keyboard.empty());
}

TEST("The wake press's release resets the Idle Timeout") {
  RecordingOutput sink;
  Controller controller(sink);
  controller.execute(putCommand(configWithIdleTimeout(5000)));
  controller.start(true, 0);

  const PedalEdge release[] = {{false, 3000}};
  play(controller, release, 0, 3000);
  CHECK_EQ(tickUntilSleep(controller, sink, 3001, 9000), 8000u);
}

TEST("Battery percent follows the LiPo discharge curve, clamped to 0-100") {
  CHECK_EQ(batteryPercent(4300), 100);
  CHECK_EQ(batteryPercent(4200), 100);
  CHECK_EQ(batteryPercent(3300), 0);
  CHECK_EQ(batteryPercent(2500), 0);
  CHECK_EQ(batteryPercent(3840), 50);
  // Between table points it interpolates, and it never goes down as the
  // voltage goes up.
  uint8_t last = 0;
  for (uint16_t mv = 3000; mv <= 4400; mv += 5) {
    const uint8_t percent = batteryPercent(mv);
    CHECK(percent >= last);
    last = percent;
  }
}

TEST("STATUS reports battery=unknown until the board measures it") {
  RecordingOutput sink;
  Controller controller(sink);
  CHECK_EQ(controller.execute("STATUS"),
           std::string("OK STATUS active=0 profiles=1 battery=unknown "
                       "firmware=") + kFirmwareVersion);
}

TEST("A battery measurement is reported to the board and shown by STATUS") {
  RecordingOutput sink;
  Controller controller(sink);
  controller.batteryMeasured(3840);
  CHECK_EQ(sink.batteryLevels.size(), 1u);
  if (!sink.batteryLevels.empty()) CHECK_EQ(sink.batteryLevels[0], 50);
  CHECK_EQ(controller.execute("STATUS"),
           std::string("OK STATUS active=0 profiles=1 battery=50 firmware=") +
               kFirmwareVersion);
}

TEST("The battery level is reported to the board only when it changes") {
  RecordingOutput sink;
  Controller controller(sink);
  controller.batteryMeasured(4200);
  controller.batteryMeasured(4250);  // still 100%
  controller.batteryMeasured(3840);
  CHECK_EQ(sink.batteryLevels.size(), 2u);
}
