#include "Base64.h"

namespace macropedal {

namespace {

const char kAlphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

int valueOf(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

}  // namespace

std::string base64Encode(const uint8_t* data, size_t length) {
  std::string out;
  out.reserve((length + 2) / 3 * 4);
  for (size_t i = 0; i < length; i += 3) {
    const size_t remaining = length - i;
    const uint32_t chunk = (static_cast<uint32_t>(data[i]) << 16) |
                           (remaining > 1 ? data[i + 1] << 8 : 0) |
                           (remaining > 2 ? data[i + 2] : 0);
    out += kAlphabet[(chunk >> 18) & 0x3F];
    out += kAlphabet[(chunk >> 12) & 0x3F];
    out += remaining > 1 ? kAlphabet[(chunk >> 6) & 0x3F] : '=';
    out += remaining > 2 ? kAlphabet[chunk & 0x3F] : '=';
  }
  return out;
}

bool base64Decode(const std::string& text, std::vector<uint8_t>& out) {
  if (text.size() % 4 != 0) return false;
  std::vector<uint8_t> bytes;
  bytes.reserve(text.size() / 4 * 3);
  for (size_t i = 0; i < text.size(); i += 4) {
    const bool last = i + 4 == text.size();
    const int padding = last ? (text[i + 3] == '=') + (text[i + 2] == '=') : 0;
    if (padding == 1 && text[i + 3] != '=') return false;
    uint32_t chunk = 0;
    for (int j = 0; j < 4; ++j) {
      const char c = text[i + j];
      int v = 0;
      if (j >= 4 - padding) {
        if (c != '=') return false;
      } else {
        v = valueOf(c);
        if (v < 0) return false;
      }
      chunk = (chunk << 6) | static_cast<uint32_t>(v);
    }
    bytes.push_back(static_cast<uint8_t>(chunk >> 16));
    if (padding < 2) bytes.push_back(static_cast<uint8_t>(chunk >> 8));
    if (padding < 1) bytes.push_back(static_cast<uint8_t>(chunk));
  }
  out.swap(bytes);
  return true;
}

}  // namespace macropedal
