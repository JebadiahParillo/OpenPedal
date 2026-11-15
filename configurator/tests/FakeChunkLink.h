// A scripted BLE-style Pedal link: the core's chunk framing over a fake GATT
// channel. The test decides when it opens, acknowledges each written chunk,
// delivers reply notifications chunk by chunk, and drops the link.
#pragma once

#include <QByteArrayList>

#include "ChunkedPedalLink.h"

class FakeChunkLink : public ChunkedPedalLink {
  Q_OBJECT

 public:
  using ChunkedPedalLink::ChunkedPedalLink;

  void open() override { setState(State::Opening); }
  void close() override { setState(State::Closed); }

  // --- Test controls ---
  void finishOpening() { setState(State::Open); }
  void drop() { setState(State::Closed); }
  // The Controller acknowledges the chunk in flight (a write with response).
  void acknowledge() { chunkWritten(); }
  // Acknowledges every chunk until nothing is in flight.
  void acknowledgeAll() {
    while (written.size() > acknowledged) {
      ++acknowledged;
      chunkWritten();
    }
  }
  void notify(const QByteArray& chunk) { chunkReceived(chunk); }

  int chunkSize = 20;  // MTU 23, the BLE default
  QByteArrayList written;
  int acknowledged = 0;

 protected:
  int maxChunkSize() const override { return chunkSize; }
  void writeChunk(const QByteArray& chunk) override { written.append(chunk); }
};
