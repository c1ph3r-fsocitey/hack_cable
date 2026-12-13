#include "DuckyScript.h"

#include <cctype>
#include <cstring>
#include <utility>

#include "HackCableConfig.h"

namespace {

using DuckyScript::Op;
using DuckyScript::Step;

bool isBlank(char c) { return c == ' ' || c == '\t'; }

std::string trim(const std::string &line) {
  size_t begin = 0;
  size_t end = line.size();
  while (begin < end && isBlank(line[begin])) ++begin;
  while (end > begin && (isBlank(line[end - 1]) || line[end - 1] == '\r')) --end;
  return line.substr(begin, end - begin);
}

// Matches a keyword at the start of the line, accepting any whitespace after it.
// On success, after is the index just past the keyword.
bool matchKeyword(const std::string &line, const char *keyword, size_t &after) {
  const size_t length = std::strlen(keyword);
  if (line.size() < length) return false;
  for (size_t i = 0; i < length; ++i) {
    if (std::toupper(static_cast<unsigned char>(line[i])) !=
        std::toupper(static_cast<unsigned char>(keyword[i]))) {
      return false;
    }
  }
  if (line.size() > length && !isBlank(line[length])) return false;
  after = length;
  return true;
}

size_t skipBlanks(const std::string &line, size_t pos) {
  while (pos < line.size() && isBlank(line[pos])) ++pos;
  return pos;
}

// Resolves one whitespace-separated token to a HID key code. A single printable
// ASCII character maps to itself; named keys and modifiers are looked up below.
bool resolveKeyToken(const std::string &token, uint8_t &code, std::string &error) {
  if (token.size() == 1) {
    const unsigned char c = static_cast<unsigned char>(token[0]);
    if (c >= 0x20 && c <= 0x7e) {
      code = c;
      return true;
    }
  }
  std::string upper;
  upper.reserve(token.size());
  for (char raw : token) {
    upper.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(raw))));
  }
  struct Entry {
    const char *name;
    uint8_t code;
  };
  static const Entry kMap[] = {
      {"CTRL", HidKey::kLeftCtrl},        {"CONTROL", HidKey::kLeftCtrl},
      {"SHIFT", HidKey::kLeftShift},      {"ALT", HidKey::kLeftAlt},
      {"GUI", HidKey::kLeftGui},          {"WINDOWS", HidKey::kLeftGui},
      {"WIN", HidKey::kLeftGui},          {"COMMAND", HidKey::kLeftGui},
      {"ENTER", HidKey::kReturn},         {"RETURN", HidKey::kReturn},
      {"ESC", HidKey::kEsc},              {"ESCAPE", HidKey::kEsc},
      {"TAB", HidKey::kTab},              {"SPACE", HidKey::kSpace},
      {"BACKSPACE", HidKey::kBackspace},  {"DELETE", HidKey::kDelete},
      {"DEL", HidKey::kDelete},           {"INSERT", HidKey::kInsert},
      {"HOME", HidKey::kHome},            {"END", HidKey::kEnd},
      {"PAGEUP", HidKey::kPageUp},        {"PAGEDOWN", HidKey::kPageDown},
      {"UP", HidKey::kUpArrow},           {"UPARROW", HidKey::kUpArrow},
      {"DOWN", HidKey::kDownArrow},       {"DOWNARROW", HidKey::kDownArrow},
      {"LEFT", HidKey::kLeftArrow},       {"LEFTARROW", HidKey::kLeftArrow},
      {"RIGHT", HidKey::kRightArrow},     {"RIGHTARROW", HidKey::kRightArrow},
      {"CAPSLOCK", HidKey::kCapsLock},
      {"F1", HidKey::kF1},   {"F2", HidKey::kF2},   {"F3", HidKey::kF3},
      {"F4", HidKey::kF4},   {"F5", HidKey::kF5},   {"F6", HidKey::kF6},
      {"F7", HidKey::kF7},   {"F8", HidKey::kF8},   {"F9", HidKey::kF9},
      {"F10", HidKey::kF10}, {"F11", HidKey::kF11}, {"F12", HidKey::kF12},
  };
  for (const Entry &entry : kMap) {
    if (upper == entry.name) {
      code = entry.code;
      return true;
    }
  }
  error = "Unknown key: " + token;
  return false;
}

bool parseString(const std::string &line, size_t after, bool newline, Step &step, std::string &error) {
  if (after >= line.size() || !isBlank(line[after])) {
    error = newline ? "STRINGLN needs text." : "STRING needs text.";
    return false;
  }
  // Keep everything after the single separator so leading spaces are typable.
  step.text = line.substr(after + 1);
  if (step.text.empty()) {
    error = newline ? "STRINGLN needs text." : "STRING needs text.";
    return false;
  }
  for (char raw : step.text) {
    const unsigned char c = static_cast<unsigned char>(raw);
    if (c < 0x20 || c > 0x7e) {
      error = "STRING supports printable ASCII only.";
      return false;
    }
  }
  step.op = newline ? Op::StringLn : Op::String;
  return true;
}

bool parseDelay(const std::string &line, size_t after, Step &step, std::string &error) {
  const size_t start = skipBlanks(line, after);
  uint32_t value = 0;
  size_t i = start;
  for (; i < line.size() && std::isdigit(static_cast<unsigned char>(line[i])); ++i) {
    value = value * 10 + static_cast<uint32_t>(line[i] - '0');
    if (value > HackCableConfig::kMaxSingleDelayMs) break;
  }
  if (i == start || i != line.size() || value > HackCableConfig::kMaxSingleDelayMs) {
    error = "DELAY must be a number from 0 to " +
            std::to_string(HackCableConfig::kMaxSingleDelayMs) + ".";
    return false;
  }
  step.op = Op::Delay;
  step.delayMs = static_cast<uint16_t>(value);
  return true;
}

// Any other line is a key or a modifier combo: a run of whitespace-separated
// tokens pressed together, then released (e.g. "ENTER", "GUI r", "CTRL SHIFT ESC").
bool parseCombo(const std::string &line, Step &step, std::string &error) {
  size_t pos = 0;
  uint8_t count = 0;
  while (true) {
    pos = skipBlanks(line, pos);
    if (pos >= line.size()) break;
    const size_t start = pos;
    while (pos < line.size() && !isBlank(line[pos])) ++pos;
    if (count >= DuckyScript::kMaxComboKeys) {
      error = "Too many keys in one line (max " + std::to_string(DuckyScript::kMaxComboKeys) + ").";
      return false;
    }
    uint8_t code = 0;
    if (!resolveKeyToken(line.substr(start, pos - start), code, error)) return false;
    step.keys[count++] = code;
  }
  if (count == 0) {
    error = "Empty command.";
    return false;
  }
  step.op = Op::KeyCombo;
  step.keyCount = count;
  return true;
}

}  // namespace

bool DuckyScript::parse(const std::string &source, std::vector<Step> &steps, std::string &error) {
  steps.clear();
  error.clear();
  if (source.empty() || source.size() > HackCableConfig::kMaxScriptBytes) {
    error = "Script must contain 1 to " + std::to_string(HackCableConfig::kMaxScriptBytes) + " bytes.";
    return false;
  }

  std::vector<Step> parsed;
  size_t commands = 0;
  uint32_t totalDelay = 0;
  size_t pos = 0;
  while (pos <= source.size()) {
    const size_t next = source.find('\n', pos);
    const std::string raw =
        (next == std::string::npos) ? source.substr(pos) : source.substr(pos, next - pos);
    pos = (next == std::string::npos) ? source.size() + 1 : next + 1;

    const std::string line = trim(raw);
    if (line.empty()) continue;
    size_t after = 0;
    if (matchKeyword(line, "REM", after)) continue;
    if (++commands > HackCableConfig::kMaxScriptCommands) {
      error = "Script is limited to " + std::to_string(HackCableConfig::kMaxScriptCommands) + " commands.";
      return false;
    }

    Step step;
    bool ok = false;
    if (matchKeyword(line, "STRINGLN", after)) {
      ok = parseString(line, after, true, step, error);
    } else if (matchKeyword(line, "STRING", after)) {
      ok = parseString(line, after, false, step, error);
    } else if (matchKeyword(line, "DELAY", after)) {
      ok = parseDelay(line, after, step, error);
    } else {
      ok = parseCombo(line, step, error);
    }
    if (!ok) return false;

    if (step.op == Op::Delay) {
      totalDelay += step.delayMs;
      if (totalDelay > HackCableConfig::kMaxScriptDelayMs) {
        error = "Total DELAY time is limited to " +
                std::to_string(HackCableConfig::kMaxScriptDelayMs) + " ms.";
        return false;
      }
    }
    parsed.push_back(std::move(step));
  }

  if (parsed.empty()) {
    error = "Script has no executable commands.";
    return false;
  }
  steps.swap(parsed);
  return true;
}

bool DuckyScript::validate(const std::string &source, std::string &error) {
  std::vector<Step> steps;
  return parse(source, steps, error);
}
