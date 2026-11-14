// Splits a byte stream into command lines (the USB serial framing).
// Portable: no Arduino dependencies.
#pragma once

#include <stddef.h>

#include <string>

namespace macropedal {

class LineFramer {
 public:
  explicit LineFramer(size_t maxLength);

  // Feeds one byte. Returns true when a line has ended; then line() holds it,
  // or overflowed() is true if it was longer than maxLength and discarded.
  bool push(char c);

  const std::string& line() const { return line_; }
  bool overflowed() const { return overflowed_; }

 private:
  size_t maxLength_;
  std::string buffer_;
  std::string line_;
  bool discarding_;
  bool overflowed_;
};

}  // namespace macropedal
