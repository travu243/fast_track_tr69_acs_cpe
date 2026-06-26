#include "travu/log.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>

namespace travu {
namespace {
std::mutex log_mutex;
bool debug_enabled = false;

std::string level_name(LogLevel level) {
  switch (level) {
    case LogLevel::Debug:
      return "DEBUG";
    case LogLevel::Info:
      return "INFO";
    case LogLevel::Warn:
      return "WARN";
    case LogLevel::Error:
      return "ERROR";
  }
  return "INFO";
}
}  // namespace

void set_log_debug(bool enabled) { debug_enabled = enabled; }

void log(LogLevel level, const std::string& message) {
  if (level == LogLevel::Debug && !debug_enabled) {
    return;
  }
  auto now = std::chrono::system_clock::now();
  std::time_t now_time = std::chrono::system_clock::to_time_t(now);
  std::tm tm{};
  gmtime_r(&now_time, &tm);
  std::lock_guard<std::mutex> lock(log_mutex);
  std::cerr << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ") << " " << level_name(level) << " "
            << message << std::endl;
}

void log_debug(const std::string& message) { log(LogLevel::Debug, message); }
void log_info(const std::string& message) { log(LogLevel::Info, message); }
void log_warn(const std::string& message) { log(LogLevel::Warn, message); }
void log_error(const std::string& message) { log(LogLevel::Error, message); }

}  // namespace travu
