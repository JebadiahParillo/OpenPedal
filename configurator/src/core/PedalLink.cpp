#include "PedalLink.h"

void PedalLink::setState(State state) {
  if (state == state_) return;
  state_ = state;
  emit stateChanged(state);
}
