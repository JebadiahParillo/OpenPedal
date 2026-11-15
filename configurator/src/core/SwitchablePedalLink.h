// A Pedal link that passes everything through to one of several others,
// chosen while it is closed: the app's Bluetooth link, or USB serial as the
// fallback. The session holds this one and never needs to know which.
#pragma once

#include <QPointer>

#include "PedalLink.h"

class SwitchablePedalLink : public PedalLink {
  Q_OBJECT

 public:
  using PedalLink::PedalLink;

  // Makes link the one in use. Refused (returning false) unless both the
  // current link and this one are closed.
  bool setLink(PedalLink* link);
  PedalLink* current() const { return link_; }

  void open() override;
  void close() override;
  void sendLine(const QByteArray& line) override;

 private:
  QPointer<PedalLink> link_;
  QMetaObject::Connection connections_[4];
};
