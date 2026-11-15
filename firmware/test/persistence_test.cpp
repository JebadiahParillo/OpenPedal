// The Controller asks the board to persist its configuration whenever it
// changes, restores it at boot, and migrates the legacy flash file.
#include <string>

#include "test_framework.h"
#include "test_support.h"

using namespace macropedal;
using namespace testsupport;

namespace {

std::vector<uint8_t> storedConfig(Controller& controller) {
  const std::string reply = controller.execute("GET CONFIG");
  std::vector<uint8_t> blob;
  base64Decode(reply.substr(std::string("OK CONFIG ").size()), blob);
  return blob;
}

bool tapSends(Controller& controller, RecordingOutput& output,
              uint8_t modifiers, uint8_t key) {
  const std::vector<KeyboardReport> reports = tapOnce(controller, output, 1000);
  return !reports.empty() && reports[0].modifiers == modifiers &&
         reports[0].keys[0] == key;
}

// A Tap sends play/pause, as the out-of-box Default Profile does. The Tap
// is sent when the Multi-press Window closes, so play past it.
bool tapPlaysOrPauses(Controller& controller, RecordingOutput& output) {
  const size_t before = output.consumer.size();
  const PedalEdge tap[] = {{true, 1000}, {false, 1080}};
  play(controller, tap, 1000, 2000);
  return output.consumer.size() == before + 2 &&
         output.consumer[before] == kMediaPlayPause &&
         output.consumer[before + 1] == 0;
}

}  // namespace

TEST("PUT CONFIG asks the board to save exactly the stored configuration") {
  RecordingOutput output;
  Controller controller(output);
  CHECK_EQ(controller.execute(putCommand(twoProfileConfig())),
           std::string("OK"));

  CHECK_EQ(output.saves.size(), 1u);
  CHECK(!output.saves.empty() && output.saves.back() == storedConfig(controller));
}

TEST("The Active Profile survives a reboot") {
  RecordingOutput before;
  Controller controller(before);
  controller.execute(putCommand(twoProfileConfig()));
  CHECK_EQ(controller.execute("SET ACTIVE 1"), std::string("OK"));
  CHECK_EQ(before.saves.size(), 2u);

  // Power cycle: a fresh Controller is handed what the board saved.
  RecordingOutput after;
  Controller rebooted(after);
  const std::vector<uint8_t>& saved = before.saves.back();
  CHECK(rebooted.loadSavedConfig(saved.data(), saved.size()));
  CHECK(tapSends(rebooted, after, kModLeftAlt, kKeyK));
  CHECK(after.saves.empty());  // loading is not a change
}

TEST("Re-selecting the Active Profile does not write flash again") {
  RecordingOutput output;
  Controller controller(output);
  controller.execute(putCommand(twoProfileConfig()));
  const size_t saves = output.saves.size();

  CHECK_EQ(controller.execute("SET ACTIVE 0"), std::string("OK"));
  CHECK_EQ(output.saves.size(), saves);
}

TEST("Rejected commands do not write flash") {
  RecordingOutput output;
  Controller controller(output);
  Config tooMany;
  for (size_t i = 0; i <= kMaxProfiles; ++i)
    tooMany.profiles.push_back(profileWithTap("P", Action()));
  controller.execute(putCommand(tooMany));
  controller.execute("SET ACTIVE 9");
  CHECK(output.saves.empty());
}

TEST("A corrupt saved configuration is ignored at boot") {
  RecordingOutput output;
  Controller controller(output);
  std::vector<uint8_t> saved = encodeConfig(twoProfileConfig());
  saved.resize(saved.size() / 2);

  CHECK(!controller.loadSavedConfig(saved.data(), saved.size()));
  CHECK(tapPlaysOrPauses(controller, output));
}

TEST("RESET restores the out-of-box configuration and saves it") {
  RecordingOutput output;
  Controller controller(output);
  controller.execute(putCommand(twoProfileConfig()));
  controller.execute("SET ACTIVE 1");

  CHECK_EQ(controller.execute("RESET"), std::string("OK"));
  const std::vector<uint8_t> defaults = encodeConfig(defaultConfig());
  CHECK(storedConfig(controller) == defaults);
  CHECK(!output.saves.empty() && output.saves.back() == defaults);
}

TEST("STATUS reports the Active Profile and firmware version") {
  RecordingOutput output;
  Controller controller(output);
  controller.execute(putCommand(twoProfileConfig()));
  controller.execute("SET ACTIVE 1");

  CHECK_EQ(controller.execute("STATUS"),
           std::string("OK STATUS active=1 profiles=2 battery=unknown "
                       "firmware=") + kFirmwareVersion);
}

TEST("The legacy modifier,key file becomes the Default Profile's Tap") {
  RecordingOutput output;
  Controller controller(output);

  CHECK(controller.migrateLegacyConfig("ALT,k\r\n"));
  CHECK(tapSends(controller, output, kModLeftAlt, kKeyK));
  CHECK_EQ(output.saves.size(), 1u);

  Config migrated;
  const std::vector<uint8_t> blob = storedConfig(controller);
  CHECK(decodeConfig(blob.data(), blob.size(), migrated, nullptr));
  CHECK_EQ(migrated.profiles.size(), 1u);
  CHECK_EQ(migrated.settings.defaultProfile, 0);
}

TEST("A migrated legacy Shortcut replaces all the media controls, so it is still sent on the press") {
  RecordingOutput output;
  Controller controller(output);
  CHECK(controller.migrateLegacyConfig("CTRL+SHIFT,m"));

  // The prototype sent its Shortcut the moment the Pedal went down. With
  // Double or Long Press still bound, it would wait for the release or the
  // Multi-press Window instead, and a hold would send mute.
  controller.pedalChanged(true, 1000);
  controller.tick(1000);
  CHECK_EQ(output.keyboard.size(), 1u);
  const PedalEdge held[] = {{false, 2000}};
  play(controller, held, 1001, 3000);
  CHECK_EQ(output.keyboard.size(), 2u);
  CHECK(output.consumer.empty());

  Config migrated;
  const std::vector<uint8_t> blob = storedConfig(controller);
  CHECK(decodeConfig(blob.data(), blob.size(), migrated, nullptr));
  for (int g = 0; g < kGestureCount && !migrated.profiles.empty(); ++g)
    if (g != kTap)
      CHECK_EQ(migrated.profiles[0].actions[g].type, Action::kNone);
}

TEST("Every legacy modifier is migrated to its HID bitmask") {
  const struct {
    const char* file;
    uint8_t modifiers;
    uint8_t key;
  } cases[] = {
      {"CTRL+SHIFT,m", kModLeftCtrl | kModLeftShift, kKeyM},
      {"CTRL,c", kModLeftCtrl, 0x06},
      {"SHIFT,z", kModLeftShift, 0x1D},
      {"NONE,5", 0, 0x22},
      {"NONE,0", 0, 0x27},
      // The prototype's configurator joined any ticked modifiers with '+'.
      {"CTRL+ALT,k", kModLeftCtrl | kModLeftAlt, kKeyK},
      {"SHIFT+ALT,a", kModLeftShift | kModLeftAlt, 0x04},
      {"CTRL+SHIFT+ALT,1", kModLeftCtrl | kModLeftShift | kModLeftAlt, 0x1E},
      // The old firmware typed an upper-case key with Shift held.
      {"CTRL,Q", kModLeftCtrl | kModLeftShift, 0x14},
  };
  for (const auto& c : cases) {
    RecordingOutput output;
    Controller controller(output);
    CHECK(controller.migrateLegacyConfig(c.file));
    if (!tapSends(controller, output, c.modifiers, c.key))
      testing::fail(__FILE__, __LINE__, std::string("wrong Tap for ") + c.file);
  }
}

TEST("An unreadable legacy file is ignored") {
  const char* files[] = {"",       "garbage", "META,k", "CTRL,",
                         "CTRL,!", "CTRL+,k", "+ALT,k"};
  for (const char* file : files) {
    RecordingOutput output;
    Controller controller(output);
    CHECK(!controller.migrateLegacyConfig(file));
    CHECK(output.saves.empty());
    CHECK(tapPlaysOrPauses(controller, output));
  }
}

TEST("A configuration that can't be saved is reported, not silently lost") {
  RecordingOutput output;
  Controller controller(output);
  output.flashBroken = true;

  CHECK_EQ(controller.execute(putCommand(twoProfileConfig())).substr(0, 11),
           std::string("ERR STORAGE"));
  CHECK_EQ(controller.execute("SET ACTIVE 1").substr(0, 11),
           std::string("ERR STORAGE"));
  CHECK_EQ(controller.execute("RESET").substr(0, 11),
           std::string("ERR STORAGE"));
}

TEST("A legacy migration that can't be saved reports failure") {
  RecordingOutput output;
  Controller controller(output);
  output.flashBroken = true;

  // The board keeps the legacy file when this returns false.
  CHECK(!controller.migrateLegacyConfig("ALT,k"));
}
