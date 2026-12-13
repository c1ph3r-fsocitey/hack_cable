#include "WebUi.h"

#include <esp_timer.h>

#include <cstdlib>
#include <string>

#include "DashboardHtml.h"
#include "DuckyScript.h"
#include "HackCableConfig.h"
#include "JsonEscape.h"

namespace {
bool validateSource(const String &source, String &error) {
  std::string message;
  if (DuckyScript::validate(std::string(source.c_str(), source.length()), message)) return true;
  error = message.c_str();
  return false;
}

bool parseId(const String &value, int &id) {
  if (value.length() == 0) return false;
  char *end = nullptr;
  const long parsed = strtol(value.c_str(), &end, 10);
  if (end == value.c_str() || !end || *end != '\0' || parsed < -1 || parsed > 255) return false;
  id = static_cast<int>(parsed);
  return true;
}

bool printableAscii(const String &value) {
  for (size_t i = 0; i < value.length(); ++i) {
    const uint8_t c = static_cast<uint8_t>(value[i]);
    if (c < 0x20 || c > 0x7e) return false;
  }
  return true;
}
}  // namespace

WebUi::WebUi(CommandQueue &queue, DeviceConfig &config, WifiManager &wifi, UsbHid &hid,
             ScriptStore &scripts)
    : queue_(queue),
      config_(config),
      wifi_(wifi),
      hid_(hid),
      scripts_(scripts),
      server_(HackCableConfig::kHttpPort) {}

void WebUi::begin() {
  server_.on("/", HTTP_GET, [this]() { sendDashboard(); });
  server_.on("/api/status", HTTP_GET, [this]() { sendStatus(); });
  server_.on("/api/config/password", HTTP_POST, [this]() { changePassword(); });
  server_.on("/api/scripts", HTTP_GET, [this]() { listScripts(); });
  server_.on("/api/scripts/save", HTTP_POST, [this]() { saveScript(); });
  server_.on("/api/scripts/delete", HTTP_DELETE, [this]() { deleteScript(); });
  server_.on("/api/scripts/run", HTTP_POST, [this]() { runScript(); });
  server_.onNotFound([this]() { notFound(); });
  server_.begin();
}

// HTTP sign-in removed: the dashboard is served without a browser password.
// Access is gated by the Wi-Fi AP password on the isolated setup network.
bool WebUi::authenticate() {
  return true;
}

void WebUi::sendDashboard() {
  if (!authenticate()) return;
  server_.sendHeader("Cache-Control", "no-store");
  server_.send_P(200, "text/html; charset=utf-8", DashboardHtml::kPage);
}

void WebUi::sendStatus() {
  if (!authenticate()) return;
  const uint64_t seconds = static_cast<uint64_t>(esp_timer_get_time()) / 1000000ULL;
  char uptime[32];
  snprintf(uptime, sizeof(uptime), "%llu d %02llu:%02llu:%02llu",
           static_cast<unsigned long long>(seconds / 86400ULL),
           static_cast<unsigned long long>((seconds / 3600ULL) % 24ULL),
           static_cast<unsigned long long>((seconds / 60ULL) % 60ULL),
           static_cast<unsigned long long>(seconds % 60ULL));

  String json;
  json.reserve(420);
  json += "{\"device\":{\"version\":\"1.0.0\",\"uptime\":\"";
  json += uptime;
  json += "\",\"freeHeapKb\":";
  json += ESP.getFreeHeap() / 1024;
  json += "},\"ap\":{\"ssid\":\"";
  json += jsonEscape(HackCableConfig::kApSsid);
  json += "\",\"ip\":\"";
  json += wifi_.ipAddress();
  json += "\",\"clients\":";
  json += wifi_.connectedClients();
  json += "},\"usb\":{\"ready\":";
  json += hid_.ready() ? "true" : "false";
  json += ",\"running\":";
  json += hid_.running() ? "true" : "false";
  json += ",\"completed\":";
  json += hid_.completedCount();
  json += ",\"failed\":";
  json += hid_.failedCount();
  json += ",\"lastDurationMs\":";
  json += hid_.lastDurationMs();
  json += ",\"lastResult\":\"";
  json += hid_.lastResult();
  json += "\"},\"commands\":{\"queued\":";
  json += queue_.size();
  json += ",\"capacity\":";
  json += HackCableConfig::kQueueCapacity;
  json += ",\"accepted\":";
  json += queue_.acceptedCount();
  json += ",\"rejected\":";
  json += queue_.rejectedCount();
  json += "}}";
  server_.sendHeader("Cache-Control", "no-store");
  server_.send(200, "application/json", json);
}

void WebUi::changePassword() {
  if (!authenticate()) return;
  if (!server_.hasArg("password")) {
    server_.send(400, "application/json", "{\"error\":\"Missing password.\"}");
    return;
  }
  const String password = server_.arg("password");
  if (password.length() < 8 || password.length() > 63) {
    server_.send(400, "application/json", "{\"error\":\"Password must contain 8 to 63 characters.\"}");
    return;
  }
  if (!printableAscii(password)) {
    server_.send(400, "application/json",
                 "{\"error\":\"Password must use printable ASCII characters.\"}");
    return;
  }
  if (!config_.setApPassword(password)) {
    server_.send(500, "application/json", "{\"error\":\"Could not save the password.\"}");
    return;
  }
  server_.send(200, "application/json", "{\"message\":\"Password saved. Restarting the access point now.\"}");
  restartAtMs_ = millis() + 800;
}

// Streamed as a chunked response so a full library never has to exist in RAM
// twice, and all slots are read in a single NVS session.
void WebUi::listScripts() {
  if (!authenticate()) return;
  server_.sendHeader("Cache-Control", "no-store");
  server_.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server_.send(200, "application/json", "");

  String chunk;
  chunk.reserve(900);
  chunk += '[';
  bool first = true;
  scripts_.forEach([&](const StoredScript &script) {
    if (!first) chunk += ',';
    first = false;
    chunk += "{\"id\":";
    chunk += script.id;
    chunk += ",\"name\":\"";
    chunk += jsonEscape(script.name);
    chunk += "\",\"source\":\"";
    chunk += jsonEscape(script.source);
    chunk += "\"}";
    if (chunk.length() >= 800) {
      server_.sendContent(chunk);
      chunk = "";
    }
  });
  chunk += ']';
  server_.sendContent(chunk);
  server_.sendContent("");
}

void WebUi::saveScript() {
  if (!authenticate()) return;
  if (!server_.hasArg("name") || !server_.hasArg("source")) {
    server_.send(400, "application/json", "{\"error\":\"Name and source are required.\"}");
    return;
  }
  const String name = server_.arg("name");
  const String source = server_.arg("source");
  String error;
  if (!validateSource(source, error)) {
    server_.send(400, "application/json", "{\"error\":\"" + jsonEscape(error) + "\"}");
    return;
  }
  int requestedId = -1;
  if (server_.hasArg("id") && !parseId(server_.arg("id"), requestedId)) {
    server_.send(400, "application/json", "{\"error\":\"Invalid script id.\"}");
    return;
  }
  uint8_t savedId = 0;
  if (!scripts_.save(requestedId, name, source, savedId)) {
    String json = "{\"error\":\"Name must be 1-24 characters; the library holds up to " +
                  String(HackCableConfig::kMaxScripts) + " scripts, each at most " +
                  String(HackCableConfig::kMaxScriptBytes) + " bytes.\"}";
    server_.send(400, "application/json", json);
    return;
  }
  String json = "{\"id\":" + String(savedId) + ",\"message\":\"Script saved on this device.\"}";
  server_.send(200, "application/json", json);
}

void WebUi::deleteScript() {
  if (!authenticate()) return;
  if (!server_.hasArg("id")) {
    server_.send(400, "application/json", "{\"error\":\"Script id is required.\"}");
    return;
  }
  int id = -1;
  if (!parseId(server_.arg("id"), id) || id < 0) {
    server_.send(400, "application/json", "{\"error\":\"Invalid script id.\"}");
    return;
  }
  if (id >= static_cast<int>(HackCableConfig::kMaxScripts) ||
      !scripts_.remove(static_cast<uint8_t>(id))) {
    server_.send(404, "application/json", "{\"error\":\"Script not found.\"}");
    return;
  }
  server_.send(200, "application/json", "{\"message\":\"Script deleted.\"}");
}

void WebUi::runScript() {
  if (!authenticate()) return;
  if (!server_.hasArg("id")) {
    server_.send(400, "application/json", "{\"error\":\"Script id is required.\"}");
    return;
  }
  int id = -1;
  if (!parseId(server_.arg("id"), id) || id < 0) {
    server_.send(400, "application/json", "{\"error\":\"Invalid script id.\"}");
    return;
  }
  StoredScript script;
  if (id >= static_cast<int>(HackCableConfig::kMaxScripts) ||
      !scripts_.get(static_cast<uint8_t>(id), script)) {
    server_.send(404, "application/json", "{\"error\":\"Script not found.\"}");
    return;
  }
  String error;
  if (!validateSource(script.source, error)) {
    server_.send(400, "application/json", "{\"error\":\"Saved script failed validation.\"}");
    return;
  }
  if (!queue_.enqueue(CommandType::DuckyScript, static_cast<uint8_t>(id))) {
    server_.send(429, "application/json", "{\"error\":\"The command queue is full.\"}");
    return;
  }
  server_.send(202, "application/json", "{\"message\":\"Script queued. Keep a plain text editor focused on the authorized USB host.\"}");
}

void WebUi::notFound() {
  if (!authenticate()) return;
  server_.send(404, "application/json", "{\"error\":\"Not found.\"}");
}

void WebUi::handleClient() { server_.handleClient(); }

bool WebUi::shouldRestart() const {
  return restartAtMs_ != 0 && static_cast<int32_t>(millis() - restartAtMs_) >= 0;
}
