// BLE configuration transport: the length-prefixed chunk framing, in both
// directions, and FORGET. The GATT service itself is board code.
#include <string>
#include <vector>

#include "ChunkFramer.h"
#include "test_framework.h"
#include "test_support.h"

using namespace macropedal;
using namespace testsupport;

namespace {

// Feeds chunks (as the BLE write callback receives them) to the framer, all
// at the given time, and collects every message that completes.
struct Receiver {
  ChunkFramer framer;
  std::vector<std::string> messages;
  size_t overflows;

  explicit Receiver(size_t maxLength) : framer(maxLength), overflows(0) {}

  void write(const std::string& chunk, uint32_t nowMs) {
    for (char c : chunk) {
      if (!framer.push(static_cast<uint8_t>(c), nowMs)) continue;
      if (framer.overflowed())
        ++overflows;
      else
        messages.push_back(framer.message());
    }
  }
};

std::string header(size_t length) {
  std::string bytes;
  bytes += static_cast<char>(length & 0xFF);
  bytes += static_cast<char>(length >> 8);
  return bytes;
}

std::string joined(const std::vector<std::string>& chunks) {
  std::string all;
  for (const std::string& chunk : chunks) all += chunk;
  return all;
}

// The largest configuration the Controller accepts: as many Profiles as fit
// with long text Sequences, under the document size limit.
Config largeConfig() {
  Config config;
  for (size_t i = 0; i < kMaxProfiles; ++i) {
    Profile profile;
    profile.name = "Profile " + std::to_string(i);
    profile.gameMatch = "game" + std::to_string(i) + ".exe";
    Action sequence;
    sequence.type = Action::kSequence;
    SequenceStep enter;
    enter.shortcut = shortcut(0, kKeyEnter);
    sequence.steps.push_back(enter);
    sequence.steps.push_back(textStep(std::string(100, 'a' + i % 26)));
    sequence.steps.push_back(enter);
    profile.actions[kTap] = sequence;
    config.profiles.push_back(profile);
  }
  return config;
}

// Carries a command to the Controller and its reply back, over the BLE
// framing with this chunk size (ATT MTU - 3), like the board and the
// Configurator do.
std::string overBle(Controller& controller, const std::string& command,
                    size_t chunkSize) {
  Receiver controllerSide(Controller::kMaxCommandLength);
  for (const std::string& chunk : frameIntoChunks(command, chunkSize))
    controllerSide.write(chunk, 0);
  if (controllerSide.messages.size() != 1) return "<no command>";

  const std::string reply = controller.execute(controllerSide.messages[0]);
  Receiver configuratorSide(65535);
  for (const std::string& chunk : frameIntoChunks(reply, chunkSize))
    configuratorSide.write(chunk, 0);
  if (configuratorSide.messages.size() != 1) return "<no reply>";
  return configuratorSide.messages[0];
}

}  // namespace

TEST("A message starts with its length, two bytes little-endian") {
  const std::vector<std::string> chunks = frameIntoChunks("VERSION", 20);

  CHECK_EQ(chunks.size(), 1u);
  CHECK_EQ(joined(chunks), header(7) + "VERSION");
}

TEST("A long message is split into chunks no bigger than the chunk size") {
  const std::string message(300, 'x');
  const std::vector<std::string> chunks = frameIntoChunks(message, 20);

  CHECK_EQ(chunks.size(), 16u);  // 302 bytes in chunks of 20
  for (const std::string& chunk : chunks) CHECK(chunk.size() <= 20u);
  CHECK_EQ(joined(chunks), header(300) + message);
}

TEST("An empty message is just its length header") {
  CHECK_EQ(joined(frameIntoChunks("", 20)), header(0));
}

TEST("A message split across chunks is reassembled") {
  Receiver receiver(64);
  receiver.write(header(7) + "VER", 0);
  CHECK(receiver.messages.empty());
  receiver.write("SI", 10);
  receiver.write("ON", 20);

  CHECK_EQ(receiver.messages.size(), 1u);
  if (receiver.messages.size() == 1)
    CHECK_EQ(receiver.messages[0], std::string("VERSION"));
}

TEST("The length header itself may be split across chunks") {
  Receiver receiver(64);
  receiver.write(header(6).substr(0, 1), 0);
  receiver.write(header(6).substr(1) + "STATUS", 5);

  CHECK_EQ(receiver.messages.size(), 1u);
  if (receiver.messages.size() == 1)
    CHECK_EQ(receiver.messages[0], std::string("STATUS"));
}

TEST("Back-to-back messages, even within one chunk, are kept apart") {
  Receiver receiver(64);
  receiver.write(header(7) + "VERSION" + header(6) + "STA", 0);
  receiver.write("TUS", 1);

  CHECK_EQ(receiver.messages.size(), 2u);
  if (receiver.messages.size() != 2) return;
  CHECK_EQ(receiver.messages[0], std::string("VERSION"));
  CHECK_EQ(receiver.messages[1], std::string("STATUS"));
}

TEST("An empty message completes on its header") {
  Receiver receiver(64);
  receiver.write(header(0), 0);

  CHECK_EQ(receiver.messages.size(), 1u);
  if (receiver.messages.size() == 1)
    CHECK_EQ(receiver.messages[0], std::string());
}

TEST("An over-long message is discarded whole and reported once") {
  Receiver receiver(8);
  receiver.write(header(10) + "0123456789" + header(7) + "VERSION", 0);

  CHECK_EQ(receiver.overflows, 1u);
  CHECK_EQ(receiver.messages.size(), 1u);
  if (receiver.messages.size() == 1)
    CHECK_EQ(receiver.messages[0], std::string("VERSION"));
}

TEST("A message that stalls is dropped, and the next chunk starts afresh") {
  Receiver receiver(64);
  receiver.write(header(7) + "VER", 1000);
  // The client gave up (or disconnected) mid-message and starts again.
  receiver.write(header(6) + "STATUS",
                 1000 + ChunkFramer::kStallTimeoutMs + 1);

  CHECK_EQ(receiver.messages.size(), 1u);
  if (receiver.messages.size() == 1)
    CHECK_EQ(receiver.messages[0], std::string("STATUS"));
}

TEST("A slow but steady message is not dropped") {
  Receiver receiver(64);
  uint32_t t = 0;
  receiver.write(header(7), t);
  for (char c : std::string("VERSION")) {
    t += ChunkFramer::kStallTimeoutMs;  // each gap is just within the limit
    receiver.write(std::string(1, c), t);
  }

  CHECK_EQ(receiver.messages.size(), 1u);
}

TEST("The stall timeout survives the millisecond counter wrapping") {
  Receiver receiver(64);
  receiver.write(header(7) + "VER", 0xFFFFFF00u);
  receiver.write("SION", 0x00000010u);  // 0x110 ms later

  CHECK_EQ(receiver.messages.size(), 1u);
}

TEST("reset() drops a partial message, as on a disconnect") {
  Receiver receiver(64);
  receiver.write(header(7) + "VER", 0);
  receiver.framer.reset();
  receiver.write(header(6) + "STATUS", 1);

  CHECK_EQ(receiver.messages.size(), 1u);
  if (receiver.messages.size() == 1)
    CHECK_EQ(receiver.messages[0], std::string("STATUS"));
}

TEST("The full configuration round-trips over BLE at the minimum MTU") {
  RecordingOutput output;
  Controller controller(output);
  const Config config = largeConfig();
  const std::string put = putCommand(config);
  CHECK(put.size() > 4000u);  // a genuinely large transfer

  CHECK_EQ(overBle(controller, put, 20), std::string("OK"));
  const std::string got = overBle(controller, "GET CONFIG", 20);
  const std::vector<uint8_t> blob = encodeConfig(config);
  CHECK(got == "OK CONFIG " + base64Encode(blob.data(), blob.size()));
}

TEST("The full configuration round-trips over BLE at a negotiated MTU") {
  RecordingOutput output;
  Controller controller(output);
  const std::string put = putCommand(largeConfig());

  CHECK_EQ(overBle(controller, put, 244), std::string("OK"));
  CHECK_EQ(overBle(controller, "GET CONFIG", 244).compare(0, 10, "OK CONFIG "),
           0);
}

TEST("The longest command any transport accepts fits the length header") {
  CHECK(Controller::kMaxCommandLength <= 0xFFFFu);
  // So does the longest reply: GET CONFIG with the largest document.
  CHECK(sizeof("OK CONFIG ") - 1 + (kMaxConfigBytes + 2) / 3 * 4 <= 0xFFFFu);
}

TEST("FORGET asks the board to clear the Bluetooth pairing") {
  RecordingOutput output;
  Controller controller(output);

  CHECK_EQ(controller.execute("FORGET"), std::string("OK"));
  CHECK_EQ(output.forgetRequests, 1u);
}

TEST("FORGET leaves the configuration alone") {
  RecordingOutput output;
  Controller controller(output);
  controller.execute(putCommand(twoProfileConfig()));
  const std::string before = controller.execute("GET CONFIG");
  const size_t saves = output.saves.size();

  controller.execute("FORGET");

  CHECK_EQ(controller.execute("GET CONFIG"), before);
  CHECK_EQ(output.saves.size(), saves);
}

TEST("FORGET works over BLE too") {
  RecordingOutput output;
  Controller controller(output);

  CHECK_EQ(overBle(controller, "FORGET", 20), std::string("OK"));
  CHECK_EQ(output.forgetRequests, 1u);
}
