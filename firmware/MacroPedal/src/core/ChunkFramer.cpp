#include "ChunkFramer.h"

#include "Time.h"

namespace macropedal {

const uint32_t ChunkFramer::kStallTimeoutMs;

std::vector<std::string> frameIntoChunks(const std::string& message,
                                         size_t chunkSize) {
  if (chunkSize < 2) chunkSize = 2;
  std::string frame;
  frame.reserve(message.size() + 2);
  frame += static_cast<char>(message.size() & 0xFF);
  frame += static_cast<char>((message.size() >> 8) & 0xFF);
  frame += message;

  std::vector<std::string> chunks;
  for (size_t at = 0; at < frame.size(); at += chunkSize)
    chunks.push_back(frame.substr(at, chunkSize));
  return chunks;
}

ChunkFramer::ChunkFramer(size_t maxLength)
    : maxLength_(maxLength),
      headerBytes_(0),
      length_(0),
      received_(0),
      overflowed_(false),
      lastByteMs_(0) {}

void ChunkFramer::reset() {
  headerBytes_ = 0;
  length_ = 0;
  received_ = 0;
  buffer_.clear();
}

bool ChunkFramer::push(uint8_t byte, uint32_t nowMs) {
  const bool midMessage = headerBytes_ > 0;
  if (midMessage && elapsed(nowMs, lastByteMs_, kStallTimeoutMs + 1)) reset();
  lastByteMs_ = nowMs;

  if (headerBytes_ < 2) {
    length_ |= static_cast<size_t>(byte) << (8 * headerBytes_);
    ++headerBytes_;
    if (headerBytes_ < 2) return false;
    if (length_ <= maxLength_) buffer_.reserve(length_);
    return received_ == length_ && complete();
  }

  if (length_ <= maxLength_) buffer_ += static_cast<char>(byte);
  ++received_;
  return received_ == length_ && complete();
}

bool ChunkFramer::complete() {
  overflowed_ = length_ > maxLength_;
  message_.clear();
  if (!overflowed_) message_.swap(buffer_);
  reset();
  return true;
}

}  // namespace macropedal
