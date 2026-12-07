#pragma once
#include <deque>
#include <mutex>
#include <string>

/// Commands received from clients, waiting for the main loop to run them.
class CommandQueue {
private:
  std::mutex mutex;
  std::deque<std::string> commands;

public:
  void push(std::string command) {
    std::lock_guard lock(mutex);
    commands.push_back(std::move(command));
  }

  /// Takes the oldest command, if any. Returns false when the queue is empty.
  bool pop(std::string &out) {
    std::lock_guard lock(mutex);
    if (commands.empty())
      return false;
    out = std::move(commands.front());
    commands.pop_front();
    return true;
  }
};
