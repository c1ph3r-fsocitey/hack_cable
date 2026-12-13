#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// HID key codes, matching the constants in Arduino's USBHIDKeyboard:
// 0x80-0x87 are modifiers, 0x88 + HID usage id covers the named keys, and
// printable ASCII (0x20-0x7E) is passed through unchanged.
namespace HidKey {
constexpr uint8_t kLeftCtrl = 0x80;
constexpr uint8_t kLeftShift = 0x81;
constexpr uint8_t kLeftAlt = 0x82;
constexpr uint8_t kLeftGui = 0x83;
constexpr uint8_t kReturn = 0xB0;
constexpr uint8_t kEsc = 0xB1;
constexpr uint8_t kBackspace = 0xB2;
constexpr uint8_t kTab = 0xB3;
constexpr uint8_t kCapsLock = 0xC1;
constexpr uint8_t kF1 = 0xC2;
constexpr uint8_t kF2 = 0xC3;
constexpr uint8_t kF3 = 0xC4;
constexpr uint8_t kF4 = 0xC5;
constexpr uint8_t kF5 = 0xC6;
constexpr uint8_t kF6 = 0xC7;
constexpr uint8_t kF7 = 0xC8;
constexpr uint8_t kF8 = 0xC9;
constexpr uint8_t kF9 = 0xCA;
constexpr uint8_t kF10 = 0xCB;
constexpr uint8_t kF11 = 0xCC;
constexpr uint8_t kF12 = 0xCD;
constexpr uint8_t kInsert = 0xD1;
constexpr uint8_t kHome = 0xD2;
constexpr uint8_t kPageUp = 0xD3;
constexpr uint8_t kDelete = 0xD4;
constexpr uint8_t kEnd = 0xD5;
constexpr uint8_t kPageDown = 0xD6;
constexpr uint8_t kRightArrow = 0xD7;
constexpr uint8_t kLeftArrow = 0xD8;
constexpr uint8_t kDownArrow = 0xD9;
constexpr uint8_t kUpArrow = 0xDA;
constexpr uint8_t kSpace = 0x20;
}  // namespace HidKey

// Parser for the bounded DuckyScript subset this firmware supports.
// This namespace is plain C++ so the grammar can be exercised on a host.
namespace DuckyScript {
enum class Op : uint8_t { String, StringLn, Delay, KeyCombo };

constexpr uint8_t kMaxComboKeys = 8;

struct Step {
  Op op = Op::Delay;
  uint16_t delayMs = 0;
  uint8_t keyCount = 0;
  uint8_t keys[kMaxComboKeys]{};
  std::string text;
};

// Parses source into executable steps. Returns false and fills error on any
// grammar, limit, or character-set violation; steps is left empty in that case.
bool parse(const std::string &source, std::vector<Step> &steps, std::string &error);

// Parses and discards the result; useful for validating before saving.
bool validate(const std::string &source, std::string &error);
}  // namespace DuckyScript
