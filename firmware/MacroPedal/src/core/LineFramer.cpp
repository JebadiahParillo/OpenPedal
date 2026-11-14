#include "LineFramer.h"

namespace macropedal {

LineFramer::LineFramer(size_t maxLength)
    : maxLength_(maxLength), discarding_(false), overflowed_(false) {}

bool LineFramer::push(char c) {
  if (c == '\r') return false;
  if (c == '\n') {
    overflowed_ = discarding_;
    line_ = discarding_ ? std::string() : buffer_;
    buffer_.clear();
    discarding_ = false;
    return true;
  }
  if (discarding_) return false;
  if (buffer_.size() >= maxLength_) {
    discarding_ = true;
    buffer_.clear();
    return false;
  }
  buffer_ += c;
  return false;
}

}  // namespace macropedal
