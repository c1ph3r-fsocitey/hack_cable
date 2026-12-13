#pragma once

#include <Arduino.h>
#include "HackCableConfig.h"

enum class CommandType : uint8_t { DuckyScript };

struct Command {
  CommandType type = CommandType::DuckyScript;
  uint8_t scriptId = 0;

  Command() = default;
  Command(CommandType commandType, uint8_t id) : type(commandType), scriptId(id) {}
};

class CommandQueue {
 public:
  bool enqueue(CommandType type, uint8_t scriptId = 0);
  bool dequeue(Command &command);
  size_t size() const;
  uint32_t acceptedCount() const { return acceptedCount_; }
  uint32_t rejectedCount() const { return rejectedCount_; }

 private:
  Command items_[HackCableConfig::kQueueCapacity]{};
  size_t head_ = 0;
  size_t tail_ = 0;
  size_t count_ = 0;
  uint32_t acceptedCount_ = 0;
  uint32_t rejectedCount_ = 0;
};
