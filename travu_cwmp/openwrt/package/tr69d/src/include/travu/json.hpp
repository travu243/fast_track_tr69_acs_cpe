#pragma once

#include <map>
#include <string>
#include <vector>

namespace travu {

std::string json_escape(const std::string& value);
std::string json_string(const std::string& value);
std::string json_array(const std::vector<std::string>& values);
std::string json_object(const std::map<std::string, std::string>& values);
std::string json_get_string(const std::string& json, const std::string& key);
std::vector<std::string> json_get_string_array(const std::string& json, const std::string& key);
std::map<std::string, std::string> json_get_string_object(const std::string& json,
                                                           const std::string& key);

}  // namespace travu
