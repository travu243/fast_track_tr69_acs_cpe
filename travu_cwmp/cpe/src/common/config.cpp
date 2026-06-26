#include "travu/config.hpp"

#include "travu/log.hpp"
#include "travu/string_util.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>

namespace travu {
namespace {

bool parse_bool(const std::string& value, bool fallback) {
  std::string v = value;
  std::transform(v.begin(), v.end(), v.begin(), [](unsigned char c) { return std::tolower(c); });
  if (v == "1" || v == "true" || v == "yes" || v == "on") {
    return true;
  }
  if (v == "0" || v == "false" || v == "no" || v == "off") {
    return false;
  }
  return fallback;
}

std::string strip_quotes(const std::string& value) {
  std::string v = trim(value);
  if (v.size() >= 2 && ((v.front() == '\'' && v.back() == '\'') ||
                        (v.front() == '"' && v.back() == '"'))) {
    return v.substr(1, v.size() - 2);
  }
  return v;
}

std::vector<std::map<std::string, std::string>> parse_parameter_sections_from_file(
    const std::string& path) {
  std::ifstream in(path);
  std::vector<std::map<std::string, std::string>> sections;
  std::map<std::string, std::string>* current = nullptr;
  std::string line;
  while (std::getline(in, line)) {
    line = trim(line);
    if (line.empty() || line[0] == '#') continue;
    if (line.rfind("config ", 0) == 0) {
      std::string rest = trim(line.substr(7));
      size_t end = rest.find_first_of(" \t");
      std::string type = strip_quotes(end == std::string::npos ? rest : rest.substr(0, end));
      if (type == "parameter") {
        sections.push_back({});
        current = &sections.back();
      } else {
        current = nullptr;
      }
    } else if (current && line.rfind("option ", 0) == 0) {
      std::string rest = trim(line.substr(7));
      size_t end = rest.find_first_of(" \t");
      if (end == std::string::npos) continue;
      std::string key = strip_quotes(rest.substr(0, end));
      std::string value = strip_quotes(rest.substr(end + 1));
      (*current)[key] = value;
    }
  }
  return sections;
}

std::string config_path(const std::string& config_name) {
  return "/etc/config/" + config_name;
}

std::string env_or_empty(const char* name) {
  const char* value = std::getenv(name);
  return value ? value : "";
}

}  // namespace

bool command_exists(const std::string& name) {
  return run_command("command -v " + shell_quote(name) + " >/dev/null 2>&1") == 0;
}

std::optional<std::string> uci_get(const std::string& key) {
  if (!command_exists("uci")) {
    return std::nullopt;
  }
  std::string cmd = "uci -q get " + shell_quote(key) + " 2>/dev/null";
  std::string out = trim(read_command(cmd));
  if (out.empty()) {
    return std::nullopt;
  }
  return out;
}

AppConfig load_app_config(const std::string& config_name) {
  AppConfig cfg;
  cfg.config_name = config_name;

  auto get = [&](const std::string& option) -> std::optional<std::string> {
    return uci_get(config_name + ".main." + option);
  };

  if (auto v = get("run_dir")) cfg.run_dir = *v;
  if (auto v = get("transformer_socket")) cfg.transformer_socket = *v;
  if (auto v = get("tr69d_socket")) {
    cfg.tr69d_socket = *v;
  } else if (auto legacy = get("cwmpd_socket")) {
    cfg.tr69d_socket = *legacy;
  }
  if (auto v = get("acs_transport")) cfg.acs_transport = *v;
  if (auto v = get("acs_url_http")) cfg.acs_url_http = *v;
  if (auto v = get("acs_url_https")) cfg.acs_url_https = *v;
  if (auto v = get("acs_username")) cfg.acs_username = *v;
  if (auto v = get("acs_password")) cfg.acs_password = *v;
  if (auto v = get("ca_cert")) cfg.ca_cert = *v;
  if (auto v = get("tls_verify")) cfg.tls_verify = parse_bool(*v, cfg.tls_verify);
  if (auto v = get("periodic_enable")) cfg.periodic_enable = parse_bool(*v, cfg.periodic_enable);
  if (auto v = get("periodic_interval")) cfg.periodic_interval = std::max(30, std::stoi(*v));
  if (auto v = get("connection_request_port")) cfg.connection_request_port = std::stoi(*v);
  if (auto v = get("connection_request_username")) cfg.connection_request_username = *v;
  if (auto v = get("connection_request_password")) cfg.connection_request_password = *v;
  if (auto v = get("allow_real_reboot")) cfg.allow_real_reboot = parse_bool(*v, false);

  if (!env_or_empty("TRAVU_ACS_URL_HTTP").empty()) cfg.acs_url_http = env_or_empty("TRAVU_ACS_URL_HTTP");
  if (!env_or_empty("TRAVU_ACS_URL_HTTPS").empty())
    cfg.acs_url_https = env_or_empty("TRAVU_ACS_URL_HTTPS");
  if (!env_or_empty("TRAVU_ACS_TRANSPORT").empty())
    cfg.acs_transport = env_or_empty("TRAVU_ACS_TRANSPORT");

  return cfg;
}

std::vector<Parameter> load_parameters(const std::string& config_name) {
  std::vector<Parameter> params;
  std::vector<std::map<std::string, std::string>> sections;

  if (command_exists("uci")) {
    std::string out = read_command("uci -q show " + shell_quote(config_name) + " 2>/dev/null");
    std::map<int, std::map<std::string, std::string>> indexed;
    std::string prefix = config_name + ".@parameter[";
    for (const auto& line : split(out, '\n')) {
      if (line.rfind(prefix, 0) != 0) continue;
      size_t idx_start = prefix.size();
      size_t idx_end = line.find(']', idx_start);
      if (idx_end == std::string::npos || idx_end + 2 >= line.size() ||
          line[idx_end + 1] != '.') {
        continue;
      }
      size_t eq = line.find('=', idx_end + 2);
      if (eq == std::string::npos) continue;
      int idx = std::stoi(line.substr(idx_start, idx_end - idx_start));
      std::string key = line.substr(idx_end + 2, eq - (idx_end + 2));
      std::string value = strip_quotes(line.substr(eq + 1));
      indexed[idx][key] = value;
    }
    for (auto& item : indexed) {
      sections.push_back(std::move(item.second));
    }
  }

  if (sections.empty()) {
    sections = parse_parameter_sections_from_file(config_path(config_name));
  }

  for (const auto& section : sections) {
    auto path_it = section.find("path");
    if (path_it == section.end() || path_it->second.empty()) {
      continue;
    }
    Parameter p;
    p.path = path_it->second;
    if (auto it = section.find("type"); it != section.end()) p.type = it->second;
    if (auto it = section.find("value"); it != section.end()) p.value = it->second;
    if (auto it = section.find("writable"); it != section.end()) p.writable = parse_bool(it->second, false);
    if (auto it = section.find("inform"); it != section.end()) p.inform = parse_bool(it->second, true);
    params.push_back(p);
  }

  return params;
}

bool set_parameter_value(const std::string& path, const std::string& value,
                         const std::string& config_name, std::string* error) {
  auto params = load_parameters(config_name);
  int idx = -1;
  bool writable = false;
  for (size_t i = 0; i < params.size(); ++i) {
    if (params[i].path == path) {
      idx = static_cast<int>(i);
      writable = params[i].writable;
      break;
    }
  }
  if (idx < 0) {
    if (error) *error = "Parameter not found: " + path;
    return false;
  }
  if (!writable) {
    if (error) *error = "Parameter is read-only: " + path;
    return false;
  }
  if (!command_exists("uci")) {
    if (error) *error = "uci command is unavailable";
    return false;
  }
  std::string key = config_name + ".@parameter[" + std::to_string(idx) + "].value";
  std::string cmd = "uci set " + shell_quote(key + "=" + value) + " && uci commit " +
                    shell_quote(config_name);
  int rc = run_command(cmd);
  if (rc != 0) {
    if (error) *error = "uci set failed for " + path;
    return false;
  }
  log_info("Updated " + path + "=" + value);
  return true;
}

}  // namespace travu
