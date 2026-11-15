// The BLE configuration framing: each message (a command, or its reply) is
// a 2-byte little-endian length followed by that many bytes, carried in
// chunks of at most one ATT payload (MTU - 3) each. Chunk boundaries carry no
// meaning; the bytes are one stream per direction. See
// docs/configuration-protocol.md. Portable: no Arduino dependencies.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <string>
#include <vector>

namespace macropedal {

// Splits a message into chunks of at most chunkSize bytes (at least 2), the
// first starting with the length header. The message must be under 64 KB.
std::vector<std::string> frameIntoChunks(const std::string& message,
                                         size_t chunkSize);

// Reassembles messages from received chunk bytes.
class ChunkFramer {
 public:
  // A message with no new byte for longer than this is abandoned, so a
  // client that gave up mid-message can't wedge the link.
  static const uint32_t kStallTimeoutMs = 2000;

  explicit ChunkFramer(size_t maxLength);

  // Feeds one received byte at time nowMs. Returns true when a message has
  // ended; then message() holds it, or overflowed() is true if its length
  // was over maxLength and its bytes were discarded.
  bool push(uint8_t byte, uint32_t nowMs);

  // Drops any partial message (for example when the link disconnects).
  void reset();

  const std::string& message() const { return message_; }
  bool overflowed() const { return overflowed_; }

 private:
  bool complete();

  size_t maxLength_;
  size_t headerBytes_;  // how many length bytes have arrived (0 to 2)
  size_t length_;       // the declared length, once both bytes are in
  size_t received_;     // payload bytes received, kept or discarded
  std::string buffer_;
  std::string message_;
  bool overflowed_;
  uint32_t lastByteMs_;
};

}  // namespace macropedal
