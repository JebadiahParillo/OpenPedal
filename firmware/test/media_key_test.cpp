// Media Key Actions send consumer-control reports, and the out-of-box
// Default Profile binds media controls.
#include <string>

#include "test_framework.h"
#include "test_support.h"

using namespace macropedal;
using namespace testsupport;

namespace {

const MediaKey kEveryMediaKey[] = {
    kMediaPlayPause, kMediaNextTrack,  kMediaPreviousTrack,
    kMediaVolumeUp,  kMediaVolumeDown, kMediaMute,
};
const size_t kMediaKeyCount = sizeof(kEveryMediaKey) / sizeof(kEveryMediaKey[0]);

Config tapConfig(const Action& tap) {
  Config config;
  config.profiles.push_back(profileWithTap("Media", tap));
  return config;
}

// Plays the edges from fromMs to toMs and returns the consumer reports sent.
template <size_t N>
std::vector<uint16_t> consumerReports(Controller& controller,
                                      RecordingOutput& output,
                                      const PedalEdge (&edges)[N],
                                      uint32_t fromMs, uint32_t toMs) {
  const size_t before = output.consumer.size();
  play(controller, edges, fromMs, toMs);
  return std::vector<uint16_t>(output.consumer.begin() + before,
                               output.consumer.end());
}

std::vector<uint16_t> pressAndRelease(uint16_t usage) {
  std::vector<uint16_t> reports;
  reports.push_back(usage);
  reports.push_back(0);
  return reports;
}

std::string usageName(uint16_t usage) {
  return "usage " + std::to_string(usage);
}

}  // namespace

TEST("Each Media Key sends its consumer-control usage, then a release, and no keyboard report") {
  for (size_t i = 0; i < kMediaKeyCount; ++i) {
    const uint16_t usage = kEveryMediaKey[i];
    RecordingOutput output;
    Controller controller(output);
    CHECK_EQ(controller.execute(putCommand(tapConfig(mediaKeyAction(usage)))),
             std::string("OK"));

    const PedalEdge tap[] = {{true, 1000}, {false, 1080}};
    if (consumerReports(controller, output, tap, 1000, 1500) !=
        pressAndRelease(usage))
      testing::fail(__FILE__, __LINE__,
                    "wrong consumer reports for " + usageName(usage));
    CHECK(output.keyboard.empty());
  }
}

TEST("A Media Key stays down as long as a Shortcut's keys do") {
  RecordingOutput output;
  Controller controller(output);
  controller.execute(putCommand(tapConfig(mediaKeyAction(kMediaMute))));

  controller.pedalChanged(true, 1000);
  controller.tick(1000 + Controller::kShortcutHoldMs - 1);
  CHECK(output.consumer == std::vector<uint16_t>(1, kMediaMute));  // still down
  controller.tick(1000 + Controller::kShortcutHoldMs);
  CHECK(output.consumer == pressAndRelease(kMediaMute));
}

TEST("Changing the Active Profile still releases a Media Key that is down") {
  RecordingOutput output;
  Controller controller(output);
  Config config = tapConfig(mediaKeyAction(kMediaVolumeUp));
  config.profiles.push_back(
      profileWithTap("Keys", shortcutAction(kModLeftAlt, kKeyK)));
  controller.execute(putCommand(config));

  controller.pedalChanged(true, 1000);
  controller.tick(1000);
  CHECK_EQ(controller.execute("SET ACTIVE 1"), std::string("OK"));
  for (uint32_t t = 1001; t <= 1100; ++t) controller.tick(t);
  CHECK(output.consumer == pressAndRelease(kMediaVolumeUp));
}

TEST("Sleep waits for a pending Media Key release to be sent") {
  RecordingOutput output;
  Controller controller(output);
  Config config = tapConfig(mediaKeyAction(kMediaPlayPause));
  config.settings.idleTimeoutMs = 5;
  controller.execute(putCommand(config));
  controller.start(false, 0);

  // Released 1 ms after the debounce lockout; the Media Key's release is
  // due at 140 ms, after the Idle Timeout from the Pedal's release (136 ms).
  const PedalEdge tap[] = {{true, 100}, {false, 131}};
  play(controller, tap, 100, 139);
  CHECK_EQ(output.sleepRequests, 0u);
  controller.tick(140);
  CHECK(output.consumer == pressAndRelease(kMediaPlayPause));
  CHECK_EQ(output.sleepRequests, 1u);
}

TEST("A fresh Controller's Default Profile: Tap is play/pause") {
  RecordingOutput output;
  Controller controller(output);
  const PedalEdge tap[] = {{true, 1000}, {false, 1080}};
  CHECK(consumerReports(controller, output, tap, 1000, 2000) ==
        pressAndRelease(kMediaPlayPause));
  CHECK(output.keyboard.empty());
}

TEST("A fresh Controller's Default Profile: Double Press is next track") {
  RecordingOutput output;
  Controller controller(output);
  const PedalEdge twice[] = {
      {true, 1000}, {false, 1080}, {true, 1200}, {false, 1280}};
  CHECK(consumerReports(controller, output, twice, 1000, 2000) ==
        pressAndRelease(kMediaNextTrack));
}

TEST("A fresh Controller's Default Profile: Long Press is mute") {
  RecordingOutput output;
  Controller controller(output);
  const PedalEdge held[] = {{true, 1000}, {false, 2000}};
  CHECK(consumerReports(controller, output, held, 1000, 2500) ==
        pressAndRelease(kMediaMute));
}

TEST("RESET brings back the media Default Profile") {
  RecordingOutput output;
  Controller controller(output);
  controller.execute(putCommand(twoProfileConfig()));
  controller.execute("SET ACTIVE 1");
  CHECK_EQ(controller.execute("RESET"), std::string("OK"));

  const PedalEdge tap[] = {{true, 1000}, {false, 1080}};
  CHECK(consumerReports(controller, output, tap, 1000, 2000) ==
        pressAndRelease(kMediaPlayPause));
  CHECK_EQ(controller.execute("STATUS").substr(0, 29),
           std::string("OK STATUS active=0 profiles=1"));
}

TEST("Only the supported Media Keys pass validation, so a put can't send any other usage") {
  for (size_t i = 0; i < kMediaKeyCount; ++i)
    CHECK(validateConfig(tapConfig(mediaKeyAction(kEveryMediaKey[i])),
                         nullptr));

  // None, Stop (0xB7), AC Home (0x223) and a nonsense usage.
  const uint16_t unsupported[] = {0x0000, 0x00B7, 0x0223, 0xFFFF};
  for (size_t i = 0; i < sizeof(unsupported) / sizeof(unsupported[0]); ++i) {
    RecordingOutput output;
    Controller controller(output);
    const std::string before = controller.execute("GET CONFIG");
    const std::string reply = controller.execute(
        putCommand(tapConfig(mediaKeyAction(unsupported[i]))));
    if (reply.compare(0, 8, "ERR RULE") != 0 ||
        reply.find("Media Key") == std::string::npos)
      testing::fail(__FILE__, __LINE__,
                    usageName(unsupported[i]) + " got: " + reply);
    CHECK_EQ(controller.execute("GET CONFIG"), before);
  }
}

TEST("A Competitive Profile may hold Media Keys") {
  Config config = tapConfig(mediaKeyAction(kMediaMute));
  config.profiles[0].competitive = true;
  CHECK(validateConfig(config, nullptr));
}
