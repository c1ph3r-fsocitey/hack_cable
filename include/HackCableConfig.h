#pragma once

#include <cstddef>
#include <cstdint>

namespace HackCableConfig {
constexpr char kApSsid[] = "Hack Cable";
// Change before deployment. WPA2 passwords must contain 8-63 characters.
constexpr char kApPassword[] = "change-me";
constexpr char kHttpUser[] = "admin";
constexpr char kHostname[] = "hackcable";
constexpr uint8_t kApChannel = 6;
constexpr uint8_t kMaxClients = 2;
constexpr uint16_t kHttpPort = 80;
constexpr size_t kQueueCapacity = 4;
constexpr uint32_t kActionCooldownMs = 1500;
// Pause between individual HID reports. Slow hosts drop characters without it.
constexpr uint32_t kKeyDelayMs = 10;
// Total script slots: the seeded starters occupy the low slots; the rest are
// free for user scripts. NVS is 32 KB, enough for every slot at full size.
constexpr size_t kMaxScripts = 32;
constexpr size_t kMaxScriptBytes = 384;
constexpr size_t kMaxScriptCommands = 40;
constexpr uint32_t kMaxScriptDelayMs = 20000;
constexpr uint16_t kMaxSingleDelayMs = 5000;
}  // namespace HackCableConfig
