#include "UsbHid.h"

#include "HackCableConfig.h"

// The parser is independent of the USB stack, so pin the shared key codes to
// the constants Arduino's USBHIDKeyboard actually expects.
static_assert(HidKey::kLeftCtrl == KEY_LEFT_CTRL, "modifier code mismatch");
static_assert(HidKey::kLeftShift == KEY_LEFT_SHIFT, "modifier code mismatch");
static_assert(HidKey::kLeftAlt == KEY_LEFT_ALT, "modifier code mismatch");
static_assert(HidKey::kLeftGui == KEY_LEFT_GUI, "modifier code mismatch");
static_assert(HidKey::kReturn == KEY_RETURN, "key code mismatch");
static_assert(HidKey::kEsc == KEY_ESC, "key code mismatch");
static_assert(HidKey::kBackspace == KEY_BACKSPACE, "key code mismatch");
static_assert(HidKey::kTab == KEY_TAB, "key code mismatch");
static_assert(HidKey::kCapsLock == KEY_CAPS_LOCK, "key code mismatch");
static_assert(HidKey::kInsert == KEY_INSERT, "key code mismatch");
static_assert(HidKey::kHome == KEY_HOME, "key code mismatch");
static_assert(HidKey::kEnd == KEY_END, "key code mismatch");
static_assert(HidKey::kPageUp == KEY_PAGE_UP, "key code mismatch");
static_assert(HidKey::kPageDown == KEY_PAGE_DOWN, "key code mismatch");
static_assert(HidKey::kDelete == KEY_DELETE, "key code mismatch");
static_assert(HidKey::kUpArrow == KEY_UP_ARROW, "key code mismatch");
static_assert(HidKey::kDownArrow == KEY_DOWN_ARROW, "key code mismatch");
static_assert(HidKey::kLeftArrow == KEY_LEFT_ARROW, "key code mismatch");
static_assert(HidKey::kRightArrow == KEY_RIGHT_ARROW, "key code mismatch");
static_assert(HidKey::kF1 == KEY_F1, "key code mismatch");
static_assert(HidKey::kF12 == KEY_F12, "key code mismatch");

void UsbHid::begin() {
  keyboard_.begin();
  USB.begin();
  begun_ = true;
}

bool UsbHid::start(const String &source, String &error) {
  if (!begun_ || running_) {
    error = "USB HID is busy.";
    lastResult_ = "not_ready";
    ++failedCount_;
    return false;
  }
  std::string message;
  const std::string text(source.c_str(), source.length());
  if (!DuckyScript::parse(text, program_, message)) {
    program_.clear();
    error = message.c_str();
    lastResult_ = "script_rejected";
    ++failedCount_;
    return false;
  }
  stepIndex_ = 0;
  charIndex_ = 0;
  startedAtMs_ = millis();
  waitUntilMs_ = startedAtMs_;
  running_ = true;
  lastResult_ = "script_running";
  Serial.printf("[ducky] Executing %u steps\n", static_cast<unsigned>(program_.size()));
  return true;
}

void UsbHid::tick() {
  if (!running_) return;
  const uint32_t now = millis();
  if (static_cast<int32_t>(now - waitUntilMs_) < 0) return;

  // Advance until a step needs time or the queue is exhausted. A payload holds
  // at most 40 commands, so even zero-delay scripts finish in one pass.
  while (stepIndex_ < program_.size()) {
    const DuckyScript::Step &step = program_[stepIndex_];
    switch (step.op) {
      case DuckyScript::Op::Delay:
        ++stepIndex_;
        charIndex_ = 0;
        if (step.delayMs == 0) continue;
        waitUntilMs_ = now + step.delayMs;
        return;
      case DuckyScript::Op::String:
      case DuckyScript::Op::StringLn: {
        if (charIndex_ < step.text.size()) {
          const uint8_t code = static_cast<uint8_t>(step.text[charIndex_++]);
          keyboard_.press(code);
          keyboard_.release(code);
          waitUntilMs_ = now + HackCableConfig::kKeyDelayMs;
          return;
        }
        if (step.op == DuckyScript::Op::StringLn) {
          keyboard_.press(HidKey::kReturn);
          keyboard_.release(HidKey::kReturn);
          ++stepIndex_;
          charIndex_ = 0;
          waitUntilMs_ = now + HackCableConfig::kKeyDelayMs;
          return;
        }
        ++stepIndex_;
        charIndex_ = 0;
        continue;
      }
      case DuckyScript::Op::KeyCombo:
        for (uint8_t i = 0; i < step.keyCount; ++i) keyboard_.press(step.keys[i]);
        keyboard_.releaseAll();
        ++stepIndex_;
        waitUntilMs_ = now + HackCableConfig::kKeyDelayMs;
        return;
    }
  }
  finish(true, "script_completed");
}

void UsbHid::finish(bool ok, const char *result) {
  keyboard_.releaseAll();
  running_ = false;
  lastDurationMs_ = millis() - startedAtMs_;
  lastResult_ = result;
  if (ok) {
    ++completedCount_;
  } else {
    ++failedCount_;
  }
  program_.clear();
  stepIndex_ = 0;
  charIndex_ = 0;
}
