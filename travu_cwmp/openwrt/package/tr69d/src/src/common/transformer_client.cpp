#include "travu/transformer_client.hpp"

#include "travu/json.hpp"
#include "travu/socket.hpp"
#include "travu/string_util.hpp"

namespace travu {
namespace {

bool path_matches(const std::string& requested, const std::string& actual) {
  std::string path = trim(requested);
  if (path.empty() || path == actual) return true;
  if (path.back() == '.') return actual.rfind(path, 0) == 0;
  return false;
}

}  // namespace

TransformerClient::TransformerClient(std::string socket_path) : socket_path_(std::move(socket_path)) {}

std::map<std::string, Parameter> TransformerClient::get(const std::vector<std::string>& paths) {
  std::map<std::string, Parameter> all;
  std::string req = "{\"op\":\"list\",\"inform_only\":\"0\"}";
  std::string resp = unix_socket_request(socket_path_, req);
  auto values = json_get_string_object(resp, "values");
  auto types = json_get_string_object(resp, "types");
  auto writables = json_get_string_object(resp, "writables");
  for (const auto& [path, value] : values) {
    Parameter p;
    p.path = path;
    p.value = value;
    if (types.count(path)) p.type = types[path];
    if (writables.count(path)) p.writable = writables[path] == "1";
    all[path] = p;
  }

  std::map<std::string, Parameter> out;
  if (paths.empty()) return all;
  for (const auto& [path, parameter] : all) {
    for (const auto& requested : paths) {
      if (path_matches(requested, path)) {
        out[path] = parameter;
        break;
      }
    }
  }
  return out;
}

bool TransformerClient::set(const std::map<std::string, std::string>& values, std::string* error) {
  std::string req = "{\"op\":\"set\",\"values\":" + json_object(values) + "}";
  std::string resp = unix_socket_request(socket_path_, req);
  bool ok = json_get_string(resp, "ok") == "1";
  if (!ok && error) *error = json_get_string(resp, "error");
  return ok;
}

std::vector<Parameter> TransformerClient::list(bool inform_only) {
  std::vector<Parameter> params;
  std::string req = std::string("{\"op\":\"list\",\"inform_only\":\"") + (inform_only ? "1" : "0") + "\"}";
  std::string resp = unix_socket_request(socket_path_, req);
  auto values = json_get_string_object(resp, "values");
  auto types = json_get_string_object(resp, "types");
  auto writables = json_get_string_object(resp, "writables");
  for (const auto& [path, value] : values) {
    Parameter p;
    p.path = path;
    p.value = value;
    if (types.count(path)) p.type = types[path];
    if (writables.count(path)) p.writable = writables[path] == "1";
    params.push_back(p);
  }
  return params;
}

}  // namespace travu
