// A Pedal link carried as length-prefixed messages in chunks, the way the
// Controller's BLE configuration service frames commands and replies (see
// "BLE transport" in docs/configuration-protocol.md). It does the framing
// with the Controller's own ChunkFramer code; an adapter supplies only the
// GATT channel: writing one chunk at a time and handing over notified chunks.
#pragma once

#include <QByteArray>
#include <QQueue>

#include <memory>

#include "PedalLink.h"

namespace macropedal {
class ChunkFramer;
}

class ChunkedPedalLink : public PedalLink {
  Q_OBJECT

 public:
  explicit ChunkedPedalLink(QObject* parent = nullptr);
  ~ChunkedPedalLink() override;

  // Frames the command and writes it chunk by chunk, each after the previous
  // one is acknowledged. Ignored unless the link is Open.
  void sendLine(const QByteArray& line) final;

 protected:
  // The largest chunk the channel takes now: the negotiated ATT MTU - 3.
  virtual int maxChunkSize() const = 0;
  // Writes one chunk to the Command characteristic, with response. The
  // adapter calls chunkWritten() once it is acknowledged.
  virtual void writeChunk(const QByteArray& chunk) = 0;

  // The chunk in flight was acknowledged; the next one is written.
  void chunkWritten();
  // A notification of the Reply characteristic arrived.
  void chunkReceived(const QByteArray& chunk);

 private:
  void onStateChanged(PedalLink::State state);
  void writeNext();

  std::unique_ptr<macropedal::ChunkFramer> framer_;
  QQueue<QByteArray> outgoing_;
  bool writing_ = false;  // a chunk is in flight, awaiting its acknowledgement
};
