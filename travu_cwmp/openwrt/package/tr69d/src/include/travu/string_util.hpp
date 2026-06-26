#pragma once

#include <string>
#include <vector>

namespace travu {

std::string trim(const std::string& value);
std::vector<std::string> split(const std::string& value, char delimiter);
std::string shell_quote(const std::string& value);
std::string read_command(const std::string& command);
int run_command(const std::string& command);
std::string replace_all(std::string value, const std::string& from, const std::string& to);

}  // namespace travu
