#pragma once

#include <Arduino.h>

// Shared JSON string escaper used by the web API and the script store.
// Drops control characters below 0x20 (except the escaped \n, \r, \t).
inline String jsonEscape(const String &value) {
  String out;
  out.reserve(value.length() + 8);
  for (size_t i = 0; i < value.length(); ++i) {
    const char c = value[i];
    if (c == '"' || c == '\\') { out += '\\'; out += c; }
    else if (c == '\n') out += "\\n";
    else if (c == '\r') out += "\\r";
    else if (c == '\t') out += "\\t";
    else if (static_cast<uint8_t>(c) >= 0x20) out += c;
  }
  return out;
}
