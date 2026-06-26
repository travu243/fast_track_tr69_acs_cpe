#pragma once

#include "travu/config.hpp"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace travu {

struct RpcRequest {
  std::string id;
  std::string method;
  std::vector<std::string> parameter_names;
  std::string parameter_path;
  bool next_level = false;
  std::map<std::string, std::string> parameter_values;
  std::string command_key;
  std::string file_type;
  std::string url;
  std::string username;
  std::string password;
  int delay_seconds = 0;
};

struct TransferResult {
  std::string command_key;
  int fault_code = 0;
  std::string fault_string = "OK";
  std::string start_time;
  std::string complete_time;
};

std::string now_iso8601();
std::string build_inform(const std::vector<std::string>& events,
                         const std::vector<Parameter>& params, int retry_count);
std::string build_empty_envelope(const std::string& id = "0");
std::string build_get_parameter_values_response(
    const std::string& id, const std::map<std::string, Parameter>& values);
std::string build_get_parameter_names_response(
    const std::string& id, const std::map<std::string, Parameter>& values,
    const std::string& parameter_path, bool next_level);
std::string build_set_parameter_values_response(const std::string& id, int status);
std::string build_reboot_response(const std::string& id);
std::string build_download_response(const std::string& id, int status, const std::string& start,
                                    const std::string& complete);
std::string build_transfer_complete(const std::string& id, const TransferResult& result);
std::string build_fault_response(const std::string& id, const std::string& method,
                                 int fault_code, const std::string& fault_string);
std::optional<RpcRequest> parse_rpc_request(const std::string& xml);
bool is_empty_response(const std::string& body);

}  // namespace travu
