#pragma once

#include <string>

namespace travu {

enum class LogLevel { Debug, Info, Warn, Error };

void set_log_debug(bool enabled);
void log(LogLevel level, const std::string& message);
void log_debug(const std::string& message);
void log_info(const std::string& message);
void log_warn(const std::string& message);
void log_error(const std::string& message);

}  // namespace travu
