#pragma once

#include <Arduino.h>

#include <functional>

#include "HackCableConfig.h"

struct StoredScript {
  uint8_t id = 0;
  String name;
  String source;
};

class ScriptStore {
 public:
  bool begin();
  size_t count() const;
  bool get(uint8_t id, StoredScript &script) const;
  bool save(int requestedId, const String &name, const String &source, uint8_t &savedId);
  bool remove(uint8_t id);
  int freeSlot() const;
  // Visits every stored script in one NVS session, avoiding one open per slot.
  void forEach(const std::function<void(const StoredScript &)> &visitor) const;
};
