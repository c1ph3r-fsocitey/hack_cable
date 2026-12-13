#include <Arduino.h>
#include "CommandQueue.h"
#include "DeviceConfig.h"
#include "HackCableConfig.h"
#include "ScriptStore.h"
#include "UsbHid.h"
#include "WebUi.h"
#include "WifiManager.h"

namespace {
CommandQueue commandQueue;
DeviceConfig deviceConfig;
WifiManager wifiManager;
UsbHid usbHid;
ScriptStore scriptStore;
WebUi webUi(commandQueue, deviceConfig, wifiManager, usbHid, scriptStore);
uint32_t nextActionAtMs = 0;

bool cooldownElapsed(uint32_t now) {
  return static_cast<int32_t>(now - nextActionAtMs) >= 0;
}
}  // namespace

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println();
  Serial.println("HackCable firmware 1.0.0");

  if (!deviceConfig.load()) {
    Serial.println("[config] Invalid saved password; using the build-time default.");
    deviceConfig.apPassword = HackCableConfig::kApPassword;
  }
  if (!deviceConfig.passwordWasStored) {
    Serial.println("[config] Change the default AP password in the dashboard before use.");
  }

  usbHid.begin();
  Serial.println("[usb] HID keyboard initialized");

  if (!scriptStore.begin()) {
    Serial.println("[scripts] Persistent script store failed to initialize");
  } else {
    Serial.printf("[scripts] %u saved scripts ready\n", static_cast<unsigned>(scriptStore.count()));
  }

  const bool apStarted = wifiManager.begin(HackCableConfig::kApSsid, deviceConfig.apPassword.c_str());
  if (apStarted) {
    Serial.printf("[wifi] AP %s ready at http://%s/\n", HackCableConfig::kApSsid,
                  wifiManager.ipAddress().c_str());
  } else {
    Serial.println("[wifi] AP startup failed");
  }

  webUi.begin();
  Serial.println("[http] Dashboard ready");

  if (!apStarted) {
    Serial.println("[wifi] Restarting in 5 seconds");
    delay(5000);
    ESP.restart();
  }
}

void loop() {
  webUi.handleClient();

  if (webUi.shouldRestart()) {
    delay(50);
    ESP.restart();
  }

  usbHid.tick();

  const uint32_t now = millis();
  if (!usbHid.running() && cooldownElapsed(now)) {
    Command command{};
    if (commandQueue.dequeue(command)) {
      StoredScript script;
      String error;
      if (scriptStore.get(command.scriptId, script)) {
        Serial.printf("[ducky] Running saved script: %s\n", script.name.c_str());
        if (!usbHid.start(script.source, error)) {
          Serial.printf("[ducky] Rejected: %s\n", error.c_str());
        }
      } else {
        Serial.println("[ducky] Script no longer exists");
      }
      nextActionAtMs = now + HackCableConfig::kActionCooldownMs;
    }
  }

  delay(2);
}
