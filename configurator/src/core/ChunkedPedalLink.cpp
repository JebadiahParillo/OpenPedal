#include "ChunkedPedalLink.h"

#include <algorithm>

#include "ChunkFramer.h"

namespace {

// A message's length field is 16 bits, so every reply fits.
const size_t kMaxReplyLength = 0xFFFF;

// Smallest useful chunk: the ATT minimum MTU (23) less the 3-byte header.
const int kMinChunkSize = 20;

}  // namespace

ChunkedPedalLink::ChunkedPedalLink(QObject* parent)
    : PedalLink(parent), framer_(new macropedal::ChunkFramer(kMaxReplyLength)) {
  connect(this, &PedalLink::stateChanged, this, &ChunkedPedalLink::onStateChanged);
}

ChunkedPedalLink::~ChunkedPedalLink() = default;

void ChunkedPedalLink::sendLine(const QByteArray& line) {
  if (state() != State::Open) return;
  const size_t chunkSize = static_cast<size_t>(std::max(kMinChunkSize, maxChunkSize()));
  for (const std::string& chunk : macropedal::frameIntoChunks(line.toStdString(), chunkSize))
    outgoing_.enqueue(QByteArray::fromStdString(chunk));
  writeNext();
}

void ChunkedPedalLink::chunkWritten() {
  if (!writing_) return;  // late, from a link that has since closed
  writing_ = false;
  emit transferProgress();
  writeNext();
}

void ChunkedPedalLink::writeNext() {
  if (writing_ || outgoing_.isEmpty() || state() != State::Open) return;
  writing_ = true;
  writeChunk(outgoing_.dequeue());
}

void ChunkedPedalLink::chunkReceived(const QByteArray& chunk) {
  if (state() != State::Open) return;
  emit transferProgress();  // a long reply is still arriving
  if (state() != State::Open) return;
  for (char byte : chunk) {
    // Time is not used: a reply that stalls is handled by the session's
    // reply timeout, which drops the link and with it the partial message.
    if (!framer_->push(static_cast<uint8_t>(byte), 0)) continue;
    emit lineReceived(QByteArray::fromStdString(framer_->message()));
    if (state() != State::Open) return;  // a handler closed the link
  }
}

// Every new connection starts both directions afresh.
void ChunkedPedalLink::onStateChanged(PedalLink::State state) {
  if (state == State::Open) return;
  framer_->reset();
  outgoing_.clear();
  writing_ = false;
}
