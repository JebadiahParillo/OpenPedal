// The BLE Pedal link's message framing (docs/configuration-protocol.md, "BLE
// transport"), against a fake GATT channel: how commands are split into
// chunks and written, and how reply chunks are put back together.
#include <QSignalSpy>
#include <QTest>

#include "FakeChunkLink.h"

namespace {

// A message: the 2-byte little-endian length, then the text.
QByteArray framed(const QByteArray& text) {
  QByteArray bytes;
  bytes.append(char(text.size() & 0xFF));
  bytes.append(char((text.size() >> 8) & 0xFF));
  return bytes + text;
}

}  // namespace

class ChunkedLinkTest : public QObject {
  Q_OBJECT

 private slots:
  void aShortCommandIsOneLengthPrefixedChunk() {
    FakeChunkLink link;
    link.open();
    link.finishOpening();

    link.sendLine("VERSION");

    QCOMPARE(link.written, QByteArrayList({QByteArray::fromHex("070056455253494F4E")}));
  }

  void aLongCommandIsSplitIntoChunksOfTheMtuLessThree_writtenOneAtATime() {
    FakeChunkLink link;
    link.chunkSize = 20;
    link.open();
    link.finishOpening();
    const QByteArray command = "PUT CONFIG " + QByteArray(50, 'A');  // 61 bytes

    link.sendLine(command);
    QCOMPARE(link.written.size(), 1);  // the next waits for the acknowledgement
    link.acknowledgeAll();

    QCOMPARE(link.written.size(), 4);  // 63 framed bytes in chunks of 20
    for (int i = 0; i < 3; ++i) QCOMPARE(link.written[i].size(), 20);
    QCOMPARE(link.written.join(), framed(command));
  }

  void eachAcknowledgedChunkReportsProgress() {
    FakeChunkLink link;
    link.open();
    link.finishOpening();
    QSignalSpy progress(&link, &PedalLink::transferProgress);

    link.sendLine(QByteArray(45, 'X'));  // 47 bytes: 3 chunks
    link.acknowledgeAll();

    QCOMPARE(progress.count(), 3);
  }

  void eachReceivedChunkReportsProgress() {
    FakeChunkLink link;
    link.open();
    link.finishOpening();
    QSignalSpy progress(&link, &PedalLink::transferProgress);
    const QByteArray bytes = framed("OK CONFIG " + QByteArray(50, 'Q'));  // 62 bytes

    for (qsizetype at = 0; at < bytes.size(); at += 20) link.notify(bytes.mid(at, 20));

    QCOMPARE(progress.count(), 4);
  }

  void theChunkSizeFollowsTheNegotiatedMtu() {
    FakeChunkLink link;
    link.chunkSize = 244;  // MTU 247
    link.open();
    link.finishOpening();

    link.sendLine(QByteArray(300, 'B'));
    link.acknowledgeAll();

    QCOMPARE(link.written.size(), 2);
    QCOMPARE(link.written[0].size(), 244);
  }

  void aReplyIsReassembledFromItsChunks() {
    FakeChunkLink link;
    link.open();
    link.finishOpening();
    QSignalSpy lines(&link, &PedalLink::lineReceived);
    const QByteArray reply = "OK CONFIG " + QByteArray(40, 'Q');
    const QByteArray bytes = framed(reply);

    for (qsizetype at = 0; at < bytes.size(); at += 20) {
      QCOMPARE(lines.count(), 0);
      link.notify(bytes.mid(at, 20));
    }

    QCOMPARE(lines.count(), 1);
    QCOMPARE(lines[0][0].toByteArray(), reply);
  }

  void chunkBoundariesCarryNoMeaning() {
    FakeChunkLink link;
    link.open();
    link.finishOpening();
    QSignalSpy lines(&link, &PedalLink::lineReceived);
    const QByteArray stream = framed("OK") + framed("OK STATUS active=0");

    // A length split across chunks, and two messages in one chunk.
    link.notify(stream.left(1));
    link.notify(stream.mid(1, 6));
    link.notify(stream.mid(7));

    QCOMPARE(lines.count(), 2);
    QCOMPARE(lines[0][0].toByteArray(), QByteArray("OK"));
    QCOMPARE(lines[1][0].toByteArray(), QByteArray("OK STATUS active=0"));
  }

  void aDropDiscardsAHalfReceivedReply() {
    FakeChunkLink link;
    link.open();
    link.finishOpening();
    QSignalSpy lines(&link, &PedalLink::lineReceived);
    link.notify(framed("OK CONFIG AAAAAAAAAAAAAAAAAAAAAAAA").left(20));

    link.drop();
    link.open();
    link.finishOpening();
    link.notify(framed("OK VERSION protocol=1"));

    QCOMPARE(lines.count(), 1);
    QCOMPARE(lines[0][0].toByteArray(), QByteArray("OK VERSION protocol=1"));
  }

  void aDropAbandonsAHalfWrittenCommand() {
    FakeChunkLink link;
    link.open();
    link.finishOpening();
    link.sendLine(QByteArray(100, 'C'));
    link.acknowledge();

    link.drop();
    link.acknowledge();  // a late acknowledgement writes nothing more
    QCOMPARE(link.written.size(), 2);

    link.written.clear();
    link.acknowledged = 0;
    link.open();
    link.finishOpening();
    link.sendLine("STATUS");
    QCOMPARE(link.written, QByteArrayList({framed("STATUS")}));
  }

  void nothingIsWrittenWhileTheLinkIsClosed() {
    FakeChunkLink link;

    link.sendLine("VERSION");

    QVERIFY(link.written.isEmpty());
  }
};

QTEST_GUILESS_MAIN(ChunkedLinkTest)
#include "tst_chunkedlink.moc"
