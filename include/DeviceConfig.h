#pragma once

#include <Arduino.h>

struct DeviceConfig {
  String apPassword;
  bool passwordWasStored = false;
  bool load();
  bool setApPassword(const String &password);
};
