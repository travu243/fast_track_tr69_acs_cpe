#include "travu/json.hpp"

#include "travu/string_util.hpp"

#include <cctype>

namespace travu {
namespace {

size_t skip_ws(const std::string& s, size_t pos) {
  while (pos < s.size() && std::isspace(static_cast<unsigned char>(s[pos]))) ++pos;
  return pos;
}

std::string parse_json_string(const std::string& s, size_t* pos) {
  std::string out;
  size_t i = skip_ws(s, *pos);
  if (i >= s.size() || s[i] != '"') {
    *pos = i;
    return out;
  }
  ++i;
  while (i < s.size()) {
    char c = s[i++];
    if (c == '"') break;
    if (c == '\\' && i < s.size()) {
      char esc = s[i++];
      switch (esc) {
        case 'n':
          out += '\n';
          break;
        case 'r':
          out += '\r';
          break;
        case 't':
          out += '\t';
          break;
        default:
          out += esc;
          break;
      }
    } else {
      out += c;
    }
  }
  *pos = i;
  return out;
}

size_t find_key_value_start(const std::string& json, const std::string& key) {
  std::string needle = json_string(key);
  size_t pos = json.find(needle);
  if (pos == std::string::npos) return pos;
  pos = json.find(':', pos + needle.size());
  if (pos == std::string::npos) return pos;
  return skip_ws(json, pos + 1);
}

}  // namespace

std::string json_escape(const std::string& value) {
  std::string out;
  for (char c : value) {
    switch (c) {
      case '\\':
        out += "\\\\";
        break;
      case '"':
        out += "\\\"";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        out += c;
        break;
    }
  }
  return out;
}

std::string json_string(const std::string& value) { return "\"" + json_escape(value) + "\""; }

std::string json_array(const std::vector<std::string>& values) {
  std::string out = "[";
  for (size_t i = 0; i < values.size(); ++i) {
    if (i) out += ",";
    out += json_string(values[i]);
  }
  out += "]";
  return out;
}

std::string json_object(const std::map<std::string, std::string>& values) {
  std::string out = "{";
  size_t i = 0;
  for (const auto& [k, v] : values) {
    if (i++) out += ",";
    out += json_string(k) + ":" + json_string(v);
  }
  out += "}";
  return out;
}

std::string json_get_string(const std::string& json, const std::string& key) {
  size_t pos = find_key_value_start(json, key);
  if (pos == std::string::npos) return "";
  return parse_json_string(json, &pos);
}

std::vector<std::string> json_get_string_array(const std::string& json, const std::string& key) {
  std::vector<std::string> values;
  size_t pos = find_key_value_start(json, key);
  if (pos == std::string::npos || pos >= json.size() || json[pos] != '[') return values;
  ++pos;
  while (pos < json.size()) {
    pos = skip_ws(json, pos);
    if (pos < json.size() && json[pos] == ']') break;
    values.push_back(parse_json_string(json, &pos));
    pos = skip_ws(json, pos);
    if (pos < json.size() && json[pos] == ',') ++pos;
  }
  return values;
}

std::map<std::string, std::string> json_get_string_object(const std::string& json,
                                                           const std::string& key) {
  std::map<std::string, std::string> values;
  size_t pos = find_key_value_start(json, key);
  if (pos == std::string::npos || pos >= json.size() || json[pos] != '{') return values;
  ++pos;
  while (pos < json.size()) {
    pos = skip_ws(json, pos);
    if (pos < json.size() && json[pos] == '}') break;
    std::string k = parse_json_string(json, &pos);
    pos = skip_ws(json, pos);
    if (pos < json.size() && json[pos] == ':') ++pos;
    std::string v = parse_json_string(json, &pos);
    values[k] = v;
    pos = skip_ws(json, pos);
    if (pos < json.size() && json[pos] == ',') ++pos;
  }
  return values;
}

}  // namespace travu
