#pragma once

#include <Arduino.h>

class WifiManager {
 public:
  bool begin(const char *ssid, const char *password);
  bool ready() const { return ready_; }
  String ipAddress() const;
  uint8_t connectedClients() const;

 private:
  bool ready_ = false;
};
