// An in-memory BLE Pedal link to the real Controller core, framed exactly as
// the board adapter's BLE configuration service frames it: the Configurator
// core's ChunkedPedalLink writes command chunks, which the Controller side
// reassembles with its own ChunkFramer; each reply goes back through
// frameIntoChunks as notifications of at most MTU - 3 bytes. Acknowledgements
// and notifications arrive asynchronously, as they would over the air.
//
// The test can cut the link part-way through a command or a reply, as Sleep
// or going out of range would.
#pragma once

#include <QMetaObject>

#include "ChunkFramer.h"
#include "ChunkedPedalLink.h"
#include "VirtualController.h"

class BleControllerLink : public ChunkedPedalLink, public VirtualController {
  Q_OBJECT

 public:
  explicit BleControllerLink(QObject* parent = nullptr)
      : ChunkedPedalLink(parent), framer_(macropedal::Controller::kMaxCommandLength) {}

  void open() override {
    setState(State::Opening);
    const int connection = connection_;
    QMetaObject::invokeMethod(this, [this, connection] {
      if (connection == connection_) setState(State::Open);
    }, Qt::QueuedConnection);
  }

  void close() override { dropLink(); }

  // --- Test controls ---
  int chunkSize = 20;  // MTU 23, the BLE default
  // The link drops while the Configurator writes this many more command
  // chunks; the last of them never arrives (-1: never).
  int dropAfterCommandChunks = -1;
  // The link drops once the Configurator has been sent this many more reply
  // chunks (-1: never).
  int dropAfterReplyChunks = -1;
  int commandChunks = 0;  // every command chunk the Controller received

 protected:
  int maxChunkSize() const override { return chunkSize; }

  void writeChunk(const QByteArray& chunk) override {
    ++commandChunks;
    if (dropAfterCommandChunks > 0 && --dropAfterCommandChunks == 0) {
      // The link drops with this chunk in the air.
      later([this] { dropLink(); });
      return;
    }
    // The write response comes first, then any reply it completed.
    later([this] { chunkWritten(); });
    for (char byte : chunk) {
      if (!framer_.push(static_cast<uint8_t>(byte), nowMs_)) continue;
      const std::string reply =
          framer_.overflowed() ? std::string(macropedal::Controller::kCommandTooLongReply)
                               : controller.execute(framer_.message());
      for (const std::string& part :
           macropedal::frameIntoChunks(reply, static_cast<size_t>(chunkSize)))
        later([this, part] {
          if (dropAfterReplyChunks == 0) return dropLink();
          if (dropAfterReplyChunks > 0) --dropAfterReplyChunks;
          chunkReceived(QByteArray::fromStdString(part));
        });
    }
  }

 private:
  // Runs f on the event loop, unless the connection it belongs to has ended.
  template <typename F>
  void later(F f) {
    const int connection = connection_;
    QMetaObject::invokeMethod(this, [this, connection, f] {
      if (connection == connection_ && state() == State::Open) f();
    }, Qt::QueuedConnection);
  }

  void dropLink() {
    ++connection_;
    framer_.reset();  // as the board does when the link drops
    setState(State::Closed);
  }

  macropedal::ChunkFramer framer_;
  int connection_ = 0;
  uint32_t nowMs_ = 0;  // the Controller's stall timer never runs out here
};
