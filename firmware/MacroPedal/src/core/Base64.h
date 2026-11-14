// Standard base64 (RFC 4648, with padding), used to carry the binary
// configuration document inside a text command line.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <string>
#include <vector>

namespace macropedal {

std::string base64Encode(const uint8_t* data, size_t length);

// Returns false if text is not valid padded base64.
bool base64Decode(const std::string& text, std::vector<uint8_t>& out);

}  // namespace macropedal
