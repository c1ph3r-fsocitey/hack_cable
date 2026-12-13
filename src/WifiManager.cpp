#include "WifiManager.h"
#include <WiFi.h>
#include "HackCableConfig.h"

bool WifiManager::begin(const char *ssid, const char *password) {
  WiFi.mode(WIFI_AP);
  WiFi.setHostname(HackCableConfig::kHostname);
  WiFi.setSleep(false);
  ready_ = WiFi.softAP(ssid, password, HackCableConfig::kApChannel,
                       false, HackCableConfig::kMaxClients);
  return ready_;
}

String WifiManager::ipAddress() const { return WiFi.softAPIP().toString(); }

uint8_t WifiManager::connectedClients() const { return WiFi.softAPgetStationNum(); }
