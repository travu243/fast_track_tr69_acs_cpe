#pragma once

#include <functional>
#include <string>

namespace travu {

using SocketHandler = std::function<std::string(const std::string&)>;

bool ensure_directory(const std::string& path);
int serve_unix_socket(const std::string& socket_path, const SocketHandler& handler,
                      bool* stop_flag = nullptr);
std::string unix_socket_request(const std::string& socket_path, const std::string& request,
                                int timeout_seconds = 5);
std::string http_status(int code, const std::string& reason, const std::string& body,
                        const std::string& extra_headers = "");

}  // namespace travu
