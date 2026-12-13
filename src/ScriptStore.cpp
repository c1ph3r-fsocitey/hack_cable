#include "ScriptStore.h"

#include <Preferences.h>

namespace {
struct SeedScript {
  const char *name;
  const char *source;
};

// Seed set written into the first slots. Entries are refreshed when
// kSeedVersion changes, unless the user has taken ownership of the slot.
const SeedScript kSeedScripts[] = {
    {"Open Calculator", "REM Opens the built-in Calculator app\nDELAY 300\nGUI r\nDELAY 300\nSTRING calc\nENTER\nDELAY 500"},
    {"Notepad says hello", "REM Opens Notepad and types a greeting\nDELAY 300\nGUI r\nDELAY 300\nSTRING notepad\nENTER\nDELAY 900\nSTRING Hello from HackCable!\nENTER"},
    {"Character speed test", "REM Types common characters at the HID keyboard rate\nDELAY 300\nGUI r\nDELAY 300\nSTRING notepad\nENTER\nDELAY 900\nSTRING abcdefghijklmnopqrstuvwxyz\nENTER\nSTRING ABCDEFGHIJKLMNOPQRSTUVWXYZ\nENTER\nSTRING 0123456789 !@#$%^&*()\nENTER\nSTRING The quick brown fox jumps over the lazy dog."},
    {"Open CMD", "REM Opens the Windows Command Prompt\nDELAY 300\nGUI r\nDELAY 300\nSTRING cmd\nENTER\nDELAY 500"},
    {"IPConfig in CMD", "REM Opens CMD, runs ipconfig, and copies the output\nDELAY 300\nGUI r\nDELAY 300\nSTRING cmd\nENTER\nDELAY 500\nSTRING ipconfig /all\nENTER\nDELAY 500\nSTRING exit\nENTER"},
    {"Open Chrome to Example.com", "REM Launches Chrome and navigates to example.com\nDELAY 300\nGUI r\nDELAY 300\nSTRING chrome\nENTER\nDELAY 500\nSTRING https://example.com\nENTER\nDELAY 3000"},
    {"PowerShell Whoami", "REM Opens PowerShell and runs whoami\nDELAY 300\nGUI r\nDELAY 300\nSTRING powershell\nENTER\nDELAY 500\nSTRING whoami\nENTER\nDELAY 500\nSTRING exit\nENTER"},
    {"Open File Explorer to Desktop", "REM Opens File Explorer and navigates to the Desktop folder\nDELAY 300\nGUI r\nDELAY 300\nSTRING explorer.exe %USERPROFILE%\\Desktop\nENTER\nDELAY 500"},
    {"Open Task Manager", "REM Opens the Windows Task Manager\nDELAY 300\nCTRL SHIFT ESC\nDELAY 500"},
    {"Open Settings", "REM Opens the Windows Settings app\nDELAY 300\nGUI r\nDELAY 300\nSTRING ms-settings:\nENTER\nDELAY 500"},
    {"Open Control Panel", "REM Opens the classic Control Panel\nDELAY 300\nGUI r\nDELAY 300\nSTRING control\nENTER\nDELAY 500"},
    {"Open Regedit", "REM Opens the Windows Registry Editor\nDELAY 300\nGUI r\nDELAY 300\nSTRING regedit\nENTER\nDELAY 500"},
    {"Open Event Viewer", "REM Opens the Windows Event Viewer\nDELAY 300\nGUI r\nDELAY 300\nSTRING eventvwr\nENTER\nDELAY 500"},
    {"Open Services.msc", "REM Opens the Windows Services management console\nDELAY 300\nGUI r\nDELAY 300\nSTRING services.msc\nENTER\nDELAY 500"},
    {"Open Paint", "REM Opens Microsoft Paint\nDELAY 300\nGUI r\nDELAY 300\nSTRING mspaint\nENTER\nDELAY 500"},
    {"Open Wordpad", "REM Opens WordPad\nDELAY 300\nGUI r\nDELAY 300\nSTRING write\nENTER\nDELAY 500"},
    {"Open Windows Terminal", "REM Opens the new Windows Terminal (Windows 10/11)\nDELAY 300\nGUI r\nDELAY 300\nSTRING wt\nENTER\nDELAY 500"},
    {"Open WSL Bash", "REM Opens Windows Subsystem for Linux Bash shell\nDELAY 300\nGUI r\nDELAY 300\nSTRING wsl\nENTER\nDELAY 500"},
    {"Run Systeminfo", "REM Opens CMD and runs systeminfo\nDELAY 300\nGUI r\nDELAY 300\nSTRING cmd\nENTER\nDELAY 500\nSTRING systeminfo\nENTER\nDELAY 500\nSTRING exit\nENTER"},
};

// Bump this to force the seed region to be rewritten on the next boot.
constexpr uint8_t kSeedVersion = 3;
constexpr size_t kSeedCount = sizeof(kSeedScripts) / sizeof(kSeedScripts[0]);

// Per-slot ownership flag. 1 means "still the untouched seed, safe to refresh";
// 0 means the user has edited, replaced, or deleted this slot, so never
// overwrite it when the seed set changes. A missing key means a fresh slot.
constexpr uint8_t kSeedUntouched = 1;
constexpr uint8_t kSeedUserOwned = 0;

void keysFor(uint8_t id, char *nameKey, size_t nameSize, char *codeKey, size_t codeSize,
             char *flagKey, size_t flagSize) {
  snprintf(nameKey, nameSize, "s%u_name", id);
  snprintf(codeKey, codeSize, "s%u_code", id);
  snprintf(flagKey, flagSize, "s%u_seed", id);
}

bool readScript(Preferences &preferences, uint8_t id, StoredScript &script) {
  char nameKey[12], codeKey[12], flagKey[12];
  keysFor(id, nameKey, sizeof(nameKey), codeKey, sizeof(codeKey), flagKey, sizeof(flagKey));
  if (!preferences.isKey(nameKey) || !preferences.isKey(codeKey)) return false;
  script.id = id;
  script.name = preferences.getString(nameKey, "");
  script.source = preferences.getString(codeKey, "");
  return true;
}

// A slot written before ownership flags existed cannot be proven pristine, so
// treat any content as the user's and never overwrite it.
bool slotHasUnclaimedContent(Preferences &preferences, uint8_t id) {
  StoredScript existing;
  return readScript(preferences, id, existing);
}

bool writeSeed(Preferences &preferences, size_t index) {
  char nameKey[12], codeKey[12], flagKey[12];
  keysFor(static_cast<uint8_t>(index), nameKey, sizeof(nameKey), codeKey, sizeof(codeKey), flagKey,
          sizeof(flagKey));
  const bool nameWritten = preferences.putString(nameKey, kSeedScripts[index].name) > 0;
  const bool codeWritten = preferences.putString(codeKey, kSeedScripts[index].source) > 0;
  if (!nameWritten || !codeWritten) {
    // Leave no half-written slot behind.
    preferences.remove(nameKey);
    preferences.remove(codeKey);
    return false;
  }
  return preferences.putUChar(flagKey, kSeedUntouched) > 0;
}
}  // namespace

bool ScriptStore::begin() {
  Preferences preferences;
  if (!preferences.begin("hackcable", false)) return false;
  bool ok = true;

  if (preferences.getUChar("seed_ver", 0) != kSeedVersion) {
    for (size_t i = 0; i < kSeedCount && i < HackCableConfig::kMaxScripts; ++i) {
      char nameKey[12], codeKey[12], flagKey[12];
      keysFor(static_cast<uint8_t>(i), nameKey, sizeof(nameKey), codeKey, sizeof(codeKey), flagKey,
              sizeof(flagKey));
      if (preferences.isKey(flagKey)) {
        if (preferences.getUChar(flagKey, kSeedUserOwned) != kSeedUntouched) continue;
      } else if (slotHasUnclaimedContent(preferences, static_cast<uint8_t>(i))) {
        preferences.putUChar(flagKey, kSeedUserOwned);
        continue;
      }
      if (!writeSeed(preferences, i)) ok = false;
    }
    // Remove seed flags left by earlier firmware revisions.
    preferences.remove("scripts_v1");
    preferences.remove("scripts_v2");
    if (ok) preferences.putUChar("seed_ver", kSeedVersion);
  } else {
    // Older firmware stored seeds without ownership flags. Claim each slot:
    // a pristine seed stays refreshable, anything else is the user's.
    for (size_t i = 0; i < kSeedCount && i < HackCableConfig::kMaxScripts; ++i) {
      char nameKey[12], codeKey[12], flagKey[12];
      keysFor(static_cast<uint8_t>(i), nameKey, sizeof(nameKey), codeKey, sizeof(codeKey), flagKey,
              sizeof(flagKey));
      if (preferences.isKey(flagKey)) continue;
      StoredScript stored;
      if (!readScript(preferences, static_cast<uint8_t>(i), stored)) {
        // The slot held a seed in the past and is empty now: it was deleted.
        preferences.putUChar(flagKey, kSeedUserOwned);
        continue;
      }
      const bool pristine =
          stored.name == kSeedScripts[i].name && stored.source == kSeedScripts[i].source;
      preferences.putUChar(flagKey, pristine ? kSeedUntouched : kSeedUserOwned);
    }
  }

  preferences.end();
  return ok;
}

size_t ScriptStore::count() const {
  Preferences preferences;
  if (!preferences.begin("hackcable", true)) return 0;
  size_t total = 0;
  for (uint8_t i = 0; i < HackCableConfig::kMaxScripts; ++i) {
    char nameKey[12], codeKey[12], flagKey[12];
    keysFor(i, nameKey, sizeof(nameKey), codeKey, sizeof(codeKey), flagKey, sizeof(flagKey));
    if (preferences.isKey(nameKey) && preferences.isKey(codeKey)) ++total;
  }
  preferences.end();
  return total;
}

bool ScriptStore::get(uint8_t id, StoredScript &script) const {
  if (id >= HackCableConfig::kMaxScripts) return false;
  Preferences preferences;
  if (!preferences.begin("hackcable", true)) return false;
  const bool found = readScript(preferences, id, script);
  preferences.end();
  return found;
}

int ScriptStore::freeSlot() const {
  Preferences preferences;
  if (!preferences.begin("hackcable", true)) return -1;
  int slot = -1;
  for (uint8_t i = 0; i < HackCableConfig::kMaxScripts; ++i) {
    char nameKey[12], codeKey[12], flagKey[12];
    keysFor(i, nameKey, sizeof(nameKey), codeKey, sizeof(codeKey), flagKey, sizeof(flagKey));
    if (!preferences.isKey(nameKey) && !preferences.isKey(codeKey)) {
      slot = i;
      break;
    }
  }
  preferences.end();
  return slot;
}

bool ScriptStore::save(int requestedId, const String &name, const String &source, uint8_t &savedId) {
  if (name.length() == 0 || name.length() > 24 || source.length() == 0 ||
      source.length() > HackCableConfig::kMaxScriptBytes) {
    return false;
  }
  for (size_t i = 0; i < name.length(); ++i) {
    const uint8_t c = static_cast<uint8_t>(name[i]);
    if (c < 0x20 || c > 0x7e) return false;
  }
  int id = requestedId;
  if (id < 0) id = freeSlot();
  if (id < 0 || id >= static_cast<int>(HackCableConfig::kMaxScripts)) return false;

  Preferences preferences;
  if (!preferences.begin("hackcable", false)) return false;
  char nameKey[12], codeKey[12], flagKey[12];
  keysFor(static_cast<uint8_t>(id), nameKey, sizeof(nameKey), codeKey, sizeof(codeKey), flagKey,
          sizeof(flagKey));
  bool ok = preferences.putString(codeKey, source) > 0;
  ok = ok && preferences.putString(nameKey, name) > 0;
  if (ok) {
    savedId = static_cast<uint8_t>(id);
    if (id < static_cast<int>(kSeedCount)) preferences.putUChar(flagKey, kSeedUserOwned);
  } else {
    // Do not leave a name without its source (or the reverse) behind.
    preferences.remove(nameKey);
    preferences.remove(codeKey);
    if (id < static_cast<int>(kSeedCount)) preferences.putUChar(flagKey, kSeedUserOwned);
  }
  preferences.end();
  return ok;
}

bool ScriptStore::remove(uint8_t id) {
  if (id >= HackCableConfig::kMaxScripts) return false;
  Preferences preferences;
  if (!preferences.begin("hackcable", false)) return false;
  char nameKey[12], codeKey[12], flagKey[12];
  keysFor(id, nameKey, sizeof(nameKey), codeKey, sizeof(codeKey), flagKey, sizeof(flagKey));
  const bool existed = preferences.isKey(nameKey) || preferences.isKey(codeKey);
  preferences.remove(nameKey);
  preferences.remove(codeKey);
  // A deleted seed must not come back on the next seed refresh.
  if (id < static_cast<int>(kSeedCount)) preferences.putUChar(flagKey, kSeedUserOwned);
  preferences.end();
  return existed;
}

void ScriptStore::forEach(const std::function<void(const StoredScript &)> &visitor) const {
  Preferences preferences;
  if (!preferences.begin("hackcable", true)) return;
  for (uint8_t i = 0; i < HackCableConfig::kMaxScripts; ++i) {
    StoredScript script;
    if (readScript(preferences, i, script)) visitor(script);
  }
  preferences.end();
}
