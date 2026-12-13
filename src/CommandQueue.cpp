#include "CommandQueue.h"

bool CommandQueue::enqueue(CommandType type, uint8_t scriptId) {
  if (count_ >= HackCableConfig::kQueueCapacity) {
    ++rejectedCount_;
    return false;
  }
  items_[tail_] = Command(type, scriptId);
  tail_ = (tail_ + 1) % HackCableConfig::kQueueCapacity;
  ++count_;
  ++acceptedCount_;
  return true;
}

bool CommandQueue::dequeue(Command &command) {
  if (count_ == 0) return false;
  command = items_[head_];
  head_ = (head_ + 1) % HackCableConfig::kQueueCapacity;
  --count_;
  return true;
}

size_t CommandQueue::size() const { return count_; }
