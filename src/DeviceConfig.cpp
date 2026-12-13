#include "DeviceConfig.h"
#include <Preferences.h>
#include "HackCableConfig.h"

bool DeviceConfig::load() {
  Preferences preferences;
  if (!preferences.begin("hackcable", true)) return false;
  passwordWasStored = preferences.isKey("ap_password");
  apPassword = preferences.getString("ap_password", HackCableConfig::kApPassword);
  preferences.end();
  return apPassword.length() >= 8 && apPassword.length() <= 63;
}

bool DeviceConfig::setApPassword(const String &password) {
  if (password.length() < 8 || password.length() > 63) return false;
  Preferences preferences;
  if (!preferences.begin("hackcable", false)) return false;
  const size_t written = preferences.putString("ap_password", password);
  preferences.end();
  if (written == 0) return false;
  apPassword = password;
  passwordWasStored = true;
  return true;
}
