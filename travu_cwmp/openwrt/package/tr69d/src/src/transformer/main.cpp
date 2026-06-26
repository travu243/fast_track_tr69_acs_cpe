#include "travu/config.hpp"
#include "travu/json.hpp"
#include "travu/log.hpp"
#include "travu/socket.hpp"
#include "travu/string_util.hpp"

#include <csignal>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <vector>

using namespace travu;

namespace {
bool stop_flag = false;

// Mark the transformer service for shutdown when procd sends a signal.
void on_signal(int) { stop_flag = true; }

struct UciMapping {
  std::string path;
  std::string uci_key;
  std::string type = "xsd:string";
  bool writable = true;
  bool inform = false;
  std::string reload_service;
  bool deferred_reload = false;
  std::string default_value;
};

// Declare writable Device.* paths that are backed by OpenWrt UCI options.
const std::vector<UciMapping>& uci_mappings() {
  static const std::vector<UciMapping> mappings = {
      {"Device.ManagementServer.PeriodicInformInterval", "omdw_cwmpd.main.periodic_interval",
       "xsd:unsignedInt", true, true, "tr69d", true, "60"},
      {"Device.ManagementServer.PeriodicInformEnable", "omdw_cwmpd.main.periodic_enable",
       "xsd:boolean", true, true, "tr69d", true, "1"},
      {"Device.ManagementServer.Username", "omdw_cwmpd.main.acs_username", "xsd:string", true,
       true, "tr69d", true},
      {"Device.ManagementServer.Password", "omdw_cwmpd.main.acs_password", "xsd:string", true,
       true, "tr69d", true},
      {"Device.ManagementServer.ConnectionRequestUsername",
       "omdw_cwmpd.main.connection_request_username", "xsd:string", true, true, "", false, "travu"},
      {"Device.ManagementServer.ConnectionRequestPassword",
       "omdw_cwmpd.main.connection_request_password", "xsd:string", true, true, "", false, "travu"},
      {"Device.X_TRAVU.TransportMode", "omdw_cwmpd.main.acs_transport", "xsd:string", true, true,
       "tr69d", true, "https"},

      {"Device.Travu_wifi.Global.enabled", "travu_wifi.main.enabled", "xsd:boolean", true, false,
       "travu-wifi-select", false},
      {"Device.Travu_wifi.Global.interval", "travu_wifi.main.interval", "xsd:unsignedInt", true,
       false, "travu-wifi-select", false},
      {"Device.Travu_wifi.Global.connect_timeout", "travu_wifi.main.connect_timeout",
       "xsd:unsignedInt", true, false, "travu-wifi-select", false},
      {"Device.Travu_wifi.Global.country", "travu_wifi.main.country", "xsd:string", true, false,
       "travu-wifi-select", false},
      {"Device.Travu_wifi.Global.band", "travu_wifi.main.band", "xsd:string", true, false,
       "travu-wifi-select", false},

      {"Device.Travu_wifi.Profile.1.ssid", "travu_wifi.profile1.ssid", "xsd:string", true, false,
       "travu-wifi-select", false},
      {"Device.Travu_wifi.Profile.1.password", "travu_wifi.profile1.key", "xsd:string", true,
       false, "travu-wifi-select", false},
      {"Device.Travu_wifi.Profile.1.encryption", "travu_wifi.profile1.encryption", "xsd:string",
       true, false, "travu-wifi-select", false},
      {"Device.Travu_wifi.Profile.2.ssid", "travu_wifi.profile2.ssid", "xsd:string", true, false,
       "travu-wifi-select", false},
      {"Device.Travu_wifi.Profile.2.password", "travu_wifi.profile2.key", "xsd:string", true, false,
       "travu-wifi-select", false},
      {"Device.Travu_wifi.Profile.2.encryption", "travu_wifi.profile2.encryption", "xsd:string",
       true, false, "travu-wifi-select", false},
      {"Device.Travu_wifi.Profile.3.ssid", "travu_wifi.profile3.ssid", "xsd:string", true, false,
       "travu-wifi-select", false},
      {"Device.Travu_wifi.Profile.3.password", "travu_wifi.profile3.key", "xsd:string", true,
       false, "travu-wifi-select", false},
      {"Device.Travu_wifi.Profile.3.encryption", "travu_wifi.profile3.encryption", "xsd:string",
       true, false, "travu-wifi-select", false},

      {"Device.Travu_acs_discover.Enabled", "travu_acs_discover.main.enabled", "xsd:boolean",
       true, false, "travu-acs-discover", false},
      {"Device.Travu_acs_discover.Interval", "travu_acs_discover.main.interval",
       "xsd:unsignedInt", true, false, "travu-acs-discover", false},
      {"Device.Travu_acs_discover.Transport", "travu_acs_discover.main.transport", "xsd:string",
       true, false, "travu-acs-discover", false},
      {"Device.Travu_acs_discover.CwmpHttpPort", "travu_acs_discover.main.cwmp_http_port",
       "xsd:unsignedInt", true, false, "travu-acs-discover", false},
      {"Device.Travu_acs_discover.CwmpHttpsPort", "travu_acs_discover.main.cwmp_https_port",
       "xsd:unsignedInt", true, false, "travu-acs-discover", false},
      {"Device.Travu_acs_discover.NbiHttpPort", "travu_acs_discover.main.nbi_http_port",
       "xsd:unsignedInt", true, false, "travu-acs-discover", false},

      {"Device.Travu_network.Lan.ipaddr", "network.lan.ipaddr", "xsd:string", true, false,
       "network", false},
      {"Device.Travu_network.Lan.netmask", "network.lan.netmask", "xsd:string", true, false,
       "network", false},
      {"Device.Travu_network.Wwan.proto", "network.wwan.proto", "xsd:string", true, false,
       "network", false},

      {"Device.Travu_dropbear.PasswordAuth", "dropbear.@dropbear[0].PasswordAuth", "xsd:string",
       true, false, "dropbear", false},
      {"Device.Travu_dropbear.RootPasswordAuth", "dropbear.@dropbear[0].RootPasswordAuth",
       "xsd:string", true, false, "dropbear", false},
      {"Device.Travu_dropbear.Port", "dropbear.@dropbear[0].Port", "xsd:unsignedInt", true,
       false, "dropbear", false},
  };
  return mappings;
}

// Find the UCI mapping for a Device.* path, if that path is mapped.
const UciMapping* find_uci_mapping(const std::string& path) {
  for (const auto& mapping : uci_mappings()) {
    if (mapping.path == path) return &mapping;
  }
  return nullptr;
}

// Extract the UCI config name from a full key such as config.section.option.
std::string uci_config_name(const std::string& uci_key) {
  size_t dot = uci_key.find('.');
  return dot == std::string::npos ? uci_key : uci_key.substr(0, dot);
}

// Build a data model parameter from the current value of its mapped UCI option.
Parameter mapped_parameter(const UciMapping& mapping) {
  Parameter p;
  p.path = mapping.path;
  p.type = mapping.type;
  p.value = uci_get(mapping.uci_key).value_or(mapping.default_value);
  p.writable = mapping.writable;
  p.inform = mapping.inform;
  return p;
}

// Restart the OpenWrt service that owns a changed UCI-backed parameter.
void reload_service(const std::string& service, bool deferred) {
  if (service.empty()) return;
  std::string action =
      "/etc/init.d/" + shell_quote(service) + " restart >/dev/null 2>&1";
  if (deferred) {
    run_command("(sleep 2; " + action + ") >/dev/null 2>&1 &");
  } else {
    run_command(action);
  }
  log_info("Reload requested for service " + service + (deferred ? " (deferred)" : ""));
}

// Write a mapped Device.* value to UCI, commit it, then reload the owning service.
bool set_uci_mapping(const UciMapping& mapping, const std::string& value, std::string* error) {
  if (!mapping.writable) {
    if (error) *error = "Parameter is read-only: " + mapping.path;
    return false;
  }
  if (!command_exists("uci")) {
    if (error) *error = "uci command is unavailable";
    return false;
  }
  std::string config = uci_config_name(mapping.uci_key);
  std::string cmd = "uci -q set " + shell_quote(mapping.uci_key + "=" + value) +
                    " && uci commit " + shell_quote(config);
  if (run_command(cmd) != 0) {
    if (error) *error = "uci set failed for " + mapping.uci_key;
    return false;
  }
  log_info("Mapped set " + mapping.path + "='" + value + "' -> " + mapping.uci_key);
  reload_service(mapping.reload_service, mapping.deferred_reload);
  return true;
}

// Load static TR-181 parameters and overlay the UCI-backed vendor parameters.
std::map<std::string, Parameter> load_all_parameters(const AppConfig& cfg) {
  std::map<std::string, Parameter> all;
  for (const auto& p : load_parameters(cfg.config_name)) {
    all[p.path] = p;
  }
  for (const auto& mapping : uci_mappings()) {
    all[mapping.path] = mapped_parameter(mapping);
  }
  return all;
}

// Serialize a successful get/list response for transformer Unix socket clients.
std::string ok_response(const std::map<std::string, Parameter>& params) {
  std::map<std::string, std::string> values;
  std::map<std::string, std::string> types;
  std::map<std::string, std::string> writables;
  for (const auto& [path, p] : params) {
    values[path] = p.value;
    types[path] = p.type;
    writables[path] = p.writable ? "1" : "0";
  }
  return "{\"ok\":\"1\",\"values\":" + json_object(values) + ",\"types\":" + json_object(types) +
         ",\"writables\":" + json_object(writables) + "}";
}

// Decide whether an actual parameter belongs to a requested Device.* path.
bool path_matches(const std::string& requested, const std::string& actual) {
  if (requested.empty() || requested == actual) return true;
  if (requested == "Device") return actual == "Device" || actual.rfind("Device.", 0) == 0;
  if (requested.back() == '.') {
    return actual.rfind(requested, 0) == 0;
  }
  return false;
}

// Return the IPv4 address OpenWrt would use as the source for outbound traffic.
std::string current_source_ip() {
  std::string cmd =
      "ip -4 route get 1.1.1.1 2>/dev/null | awk '{for(i=1;i<=NF;i++) if ($i==\"src\") {print "
      "$(i+1); exit}}'";
  return trim(read_command(cmd));
}

// Fill dynamic runtime-only values such as ACS URL, CR URL, and current IP.
void apply_runtime_values(std::map<std::string, Parameter>* selected, const AppConfig& cfg) {
  AppConfig live_cfg = load_app_config(cfg.config_name);
  std::string ip = current_source_ip();
  if (auto it = selected->find("Device.ManagementServer.URL"); it != selected->end()) {
    it->second.value =
        live_cfg.acs_transport == "http" ? live_cfg.acs_url_http : live_cfg.acs_url_https;
  }
  if (ip.empty()) return;

  if (auto it = selected->find("Device.ManagementServer.ConnectionRequestURL");
      it != selected->end()) {
    it->second.value =
        "http://" + ip + ":" + std::to_string(live_cfg.connection_request_port) + "/";
  }
  if (auto it = selected->find("Device.IP.Interface.1.IPv4Address.1.IPAddress");
      it != selected->end()) {
    it->second.value = ip;
  }
}

// Keep ManagementServer.URL and main ACS transport/URL options in sync.
bool sync_special_main_options(const AppConfig& cfg, const std::string& path,
                               const std::string& value, std::string* error) {
  if (path != "Device.ManagementServer.URL") {
    return true;
  }
  if (!command_exists("uci")) {
    if (error) *error = "uci command is unavailable";
    return false;
  }
  auto set_main = [&](const std::string& option, const std::string& v) {
    run_command("uci -q set " + shell_quote(cfg.config_name + ".main." + option + "=" + v));
  };
  if (value.rfind("http://", 0) == 0) {
    set_main("acs_transport", "http");
    set_main("acs_url_http", value);
  } else if (value.rfind("https://", 0) == 0) {
    set_main("acs_transport", "https");
    set_main("acs_url_https", value);
  } else {
    if (error) *error = "ManagementServer.URL must start with http:// or https://";
    return false;
  }
  if (run_command("uci commit " + shell_quote(cfg.config_name)) != 0) {
    if (error) *error = "uci commit failed for " + cfg.config_name;
    return false;
  }
  log_info("Mapped set " + path + "='" + value + "' -> " + cfg.config_name + ".main");
  reload_service("tr69d", true);
  return true;
}

// Select all parameters that match requested paths, optionally only Inform parameters.
std::map<std::string, Parameter> select_parameters(const std::map<std::string, Parameter>& params,
                                                   const std::vector<std::string>& paths,
                                                   bool inform_only) {
  std::map<std::string, Parameter> selected;
  for (const auto& [path, p] : params) {
    if (inform_only && !p.inform) continue;
    if (paths.empty()) {
      selected[path] = p;
      continue;
    }
    for (const auto& requested : paths) {
      if (path_matches(requested, path)) selected[path] = p;
    }
  }
  return selected;
}

// Join remaining CLI arguments so values with spaces can be set from shell.
std::string join_args(int argc, char** argv, int start) {
  std::ostringstream out;
  for (int i = start; i < argc; ++i) {
    if (i > start) out << " ";
    out << argv[i];
  }
  return out.str();
}

// Implement foreground "transformer get/set" CLI commands via the daemon socket.
int transformer_cli(const AppConfig& cfg, int argc, char** argv) {
  std::string cmd = argc > 1 ? argv[1] : "";
  if (cmd == "get" || cmd == "list") {
    std::string path = argc > 2 ? argv[2] : "Device.";
    std::string req = "{\"op\":\"get\",\"paths\":" + json_array({path}) + "}";
    std::string resp = unix_socket_request(cfg.transformer_socket, req, 5);
    if (json_get_string(resp, "ok") != "1") {
      std::string error = json_get_string(resp, "error");
      std::cerr << (error.empty() ? "transformer daemon is not responding" : error) << "\n";
      return 1;
    }
    auto values = json_get_string_object(resp, "values");
    if (values.empty()) return 1;
    for (const auto& [p, v] : values) {
      std::cout << p << "='" << v << "'\n";
    }
    return 0;
  }

  if (cmd == "set") {
    if (argc < 3) {
      std::cerr << "usage: transformer set Device.Path=value\n";
      return 2;
    }
    std::string path;
    std::string value;
    std::string first = argv[2];
    size_t eq = first.find('=');
    if (eq != std::string::npos) {
      path = first.substr(0, eq);
      value = first.substr(eq + 1);
    } else if (argc > 3) {
      path = first;
      value = join_args(argc, argv, 3);
    } else {
      std::cerr << "usage: transformer set Device.Path=value\n";
      return 2;
    }
    std::string req = "{\"op\":\"set\",\"values\":" + json_object({{path, value}}) + "}";
    std::string resp = unix_socket_request(cfg.transformer_socket, req, 5);
    if (json_get_string(resp, "ok") != "1") {
      std::string error = json_get_string(resp, "error");
      std::cerr << (error.empty() ? "transformer daemon is not responding" : error) << "\n";
      return 1;
    }
    std::cout << path << "='" << value << "'\n";
    return 0;
  }

  std::cout << "usage: transformer get Device.[path]\n"
            << "       transformer set Device.Path=value\n";
  return 2;
}
}  // namespace

// Run as either the data model daemon or a small CLI wrapper for trg/trs.
int main(int argc, char** argv) {
  std::signal(SIGINT, on_signal);
  std::signal(SIGTERM, on_signal);

  AppConfig cfg = load_app_config();
  if (argc > 1) {
    return transformer_cli(cfg, argc, argv);
  }

  ensure_directory(cfg.run_dir);
  log_info("transformer starting");

  // Handle get/list/set JSON requests from tr69d, trg, and trs.
  auto handler = [&](const std::string& request) -> std::string {
    std::string op = json_get_string(request, "op");
    auto params = load_all_parameters(cfg);

    if (op == "list") {
      bool inform_only = json_get_string(request, "inform_only") == "1";
      std::map<std::string, Parameter> selected = select_parameters(params, {}, inform_only);
      apply_runtime_values(&selected, cfg);
      return ok_response(selected);
    }

    if (op == "get") {
      auto paths = json_get_string_array(request, "paths");
      std::map<std::string, Parameter> selected = select_parameters(params, paths, false);
      apply_runtime_values(&selected, cfg);
      return ok_response(selected);
    }

    if (op == "set") {
      auto values = json_get_string_object(request, "values");
      for (const auto& [path, value] : values) {
        std::string error;
        if (!sync_special_main_options(cfg, path, value, &error)) {
          return "{\"ok\":\"0\",\"error\":" + json_string(error) + "}";
        }
        if (const UciMapping* mapping = find_uci_mapping(path)) {
          if (!set_uci_mapping(*mapping, value, &error)) {
            return "{\"ok\":\"0\",\"error\":" + json_string(error) + "}";
          }
          continue;
        }
        if (!set_parameter_value(path, value, cfg.config_name, &error)) {
          return "{\"ok\":\"0\",\"error\":" + json_string(error) + "}";
        }
      }
      return "{\"ok\":\"1\"}";
    }

    return "{\"ok\":\"0\",\"error\":\"unknown operation\"}";
  };

  int rc = serve_unix_socket(cfg.transformer_socket, handler, &stop_flag);
  log_info("transformer stopped");
  return rc;
}
