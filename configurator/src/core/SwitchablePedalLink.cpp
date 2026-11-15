#include "SwitchablePedalLink.h"

bool SwitchablePedalLink::setLink(PedalLink* link) {
  if (link == link_) return true;
  if (state() != State::Closed || (link && link->state() != State::Closed))
    return false;
  for (QMetaObject::Connection& connection : connections_) disconnect(connection);
  link_ = link;
  if (!link_) return true;
  connections_[0] = connect(link_, &PedalLink::stateChanged, this,
                            [this](State state) { setState(state); });
  connections_[1] = connect(link_, &PedalLink::lineReceived, this,
                            &PedalLink::lineReceived);
  connections_[2] = connect(link_, &PedalLink::errorOccurred, this,
                            &PedalLink::errorOccurred);
  connections_[3] = connect(link_, &PedalLink::transferProgress, this,
                            &PedalLink::transferProgress);
  return true;
}

void SwitchablePedalLink::open() {
  if (!link_) {
    emit errorOccurred(tr("Choose how to connect first."));
    return;
  }
  link_->open();
}

void SwitchablePedalLink::close() {
  if (link_) link_->close();
  setState(State::Closed);
}

void SwitchablePedalLink::sendLine(const QByteArray& line) {
  if (link_ && state() == State::Open) link_->sendLine(line);
}
