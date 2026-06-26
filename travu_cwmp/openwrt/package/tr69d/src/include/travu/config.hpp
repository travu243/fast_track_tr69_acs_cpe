#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace travu {

struct AppConfig {
  std::string config_name = "omdw_cwmpd";
  std::string run_dir = "/var/run/travu";
  std::string transformer_socket = "/var/run/travu/transformer.sock";
  std::string tr69d_socket = "/var/run/travu/tr69d.sock";
  std::string acs_transport = "https";
  std::string acs_url_http = "http://acs.local:7547/";
  std::string acs_url_https = "https://acs.local:7548/";
  std::string acs_username;
  std::string acs_password;
  std::string ca_cert = "/etc/ssl/certs/travu-acs.pem";
  bool tls_verify = false;
  bool periodic_enable = true;
  int periodic_interval = 60;
  int connection_request_port = 30005;
  std::string connection_request_username = "travu";
  std::string connection_request_password = "travu";
  bool allow_real_reboot = false;
};

struct Parameter {
  std::string path;
  std::string type = "xsd:string";
  std::string value;
  bool writable = false;
  bool inform = true;
};

AppConfig load_app_config(const std::string& config_name = "omdw_cwmpd");
std::vector<Parameter> load_parameters(const std::string& config_name = "omdw_cwmpd");
bool set_parameter_value(const std::string& path, const std::string& value,
                         const std::string& config_name = "omdw_cwmpd",
                         std::string* error = nullptr);
std::optional<std::string> uci_get(const std::string& key);
bool command_exists(const std::string& name);

}  // namespace travu
