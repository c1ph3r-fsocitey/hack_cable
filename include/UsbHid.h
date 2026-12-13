#pragma once

#include <Arduino.h>
#include <USB.h>
#include <USBHIDKeyboard.h>

#include <vector>

#include "DuckyScript.h"

// Drives the HID keyboard without blocking loop(): start() parses and arms a
// script, then tick() advances it by one keystroke or delay per call.
class UsbHid {
 public:
  void begin();
  bool start(const String &source, String &error);
  void tick();
  bool ready() const { return begun_; }
  bool running() const { return running_; }
  uint32_t completedCount() const { return completedCount_; }
  uint32_t failedCount() const { return failedCount_; }
  uint32_t lastDurationMs() const { return lastDurationMs_; }
  const char *lastResult() const { return lastResult_; }

 private:
  void finish(bool ok, const char *result);

  USBHIDKeyboard keyboard_;
  std::vector<DuckyScript::Step> program_;
  size_t stepIndex_ = 0;
  size_t charIndex_ = 0;
  uint32_t waitUntilMs_ = 0;
  uint32_t startedAtMs_ = 0;
  bool begun_ = false;
  bool running_ = false;
  uint32_t completedCount_ = 0;
  uint32_t failedCount_ = 0;
  uint32_t lastDurationMs_ = 0;
  const char *lastResult_ = "never_run";
};
