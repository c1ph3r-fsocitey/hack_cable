#pragma once

#include <Arduino.h>
#include <WebServer.h>

#include "CommandQueue.h"
#include "DeviceConfig.h"
#include "ScriptStore.h"
#include "UsbHid.h"
#include "WifiManager.h"

class WebUi {
 public:
  WebUi(CommandQueue &queue, DeviceConfig &config, WifiManager &wifi, UsbHid &hid, ScriptStore &scripts);
  void begin();
  void handleClient();
  bool shouldRestart() const;

 private:
  bool authenticate();
  void sendDashboard();
  void sendStatus();
  void changePassword();
  void listScripts();
  void saveScript();
  void deleteScript();
  void runScript();
  void notFound();

  CommandQueue &queue_;
  DeviceConfig &config_;
  WifiManager &wifi_;
  UsbHid &hid_;
  ScriptStore &scripts_;
  WebServer server_;
  uint32_t restartAtMs_ = 0;
};
