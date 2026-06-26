#include "travu/socket.hpp"

#include "travu/log.hpp"

#include <cerrno>
#include <cstring>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>

namespace travu {

bool ensure_directory(const std::string& path) {
  if (path.empty()) {
    return false;
  }
  if (mkdir(path.c_str(), 0755) == 0 || errno == EEXIST) {
    return true;
  }
  log_error("mkdir failed for " + path + ": " + std::strerror(errno));
  return false;
}

int serve_unix_socket(const std::string& socket_path, const SocketHandler& handler,
                      bool* stop_flag) {
  int server = socket(AF_UNIX, SOCK_STREAM, 0);
  if (server < 0) {
    log_error("socket(AF_UNIX) failed");
    return 1;
  }

  unlink(socket_path.c_str());

  sockaddr_un addr{};
  addr.sun_family = AF_UNIX;
  std::strncpy(addr.sun_path, socket_path.c_str(), sizeof(addr.sun_path) - 1);

  if (bind(server, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
    log_error("bind failed for " + socket_path + ": " + std::strerror(errno));
    close(server);
    return 2;
  }
  chmod(socket_path.c_str(), 0660);

  if (listen(server, 16) < 0) {
    log_error("listen failed for " + socket_path);
    close(server);
    return 3;
  }

  log_info("Listening on " + socket_path);
  while (!stop_flag || !*stop_flag) {
    int client = accept(server, nullptr, nullptr);
    if (client < 0) {
      if (errno == EINTR) continue;
      log_warn("accept failed on " + socket_path + ": " + std::strerror(errno));
      continue;
    }
    std::string request;
    char buf[1024];
    ssize_t n = 0;
    while ((n = read(client, buf, sizeof(buf))) > 0) {
      request.append(buf, static_cast<size_t>(n));
      if (request.find('\n') != std::string::npos) break;
    }
    std::string response = handler(request);
    if (!response.empty() && response.back() != '\n') response += "\n";
    (void)write(client, response.data(), response.size());
    close(client);
  }

  close(server);
  unlink(socket_path.c_str());
  return 0;
}

std::string unix_socket_request(const std::string& socket_path, const std::string& request,
                                int timeout_seconds) {
  int client = socket(AF_UNIX, SOCK_STREAM, 0);
  if (client < 0) {
    return "{\"ok\":\"0\",\"error\":\"socket failed\"}";
  }
  timeval tv{};
  tv.tv_sec = timeout_seconds;
  setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
  setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

  sockaddr_un addr{};
  addr.sun_family = AF_UNIX;
  std::strncpy(addr.sun_path, socket_path.c_str(), sizeof(addr.sun_path) - 1);
  if (connect(client, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
    close(client);
    return "{\"ok\":\"0\",\"error\":\"connect failed\"}";
  }
  std::string wire = request;
  if (wire.empty() || wire.back() != '\n') wire += "\n";
  (void)write(client, wire.data(), wire.size());
  shutdown(client, SHUT_WR);

  std::string response;
  char buf[1024];
  ssize_t n = 0;
  while ((n = read(client, buf, sizeof(buf))) > 0) {
    response.append(buf, static_cast<size_t>(n));
  }
  close(client);
  return response;
}

std::string http_status(int code, const std::string& reason, const std::string& body,
                        const std::string& extra_headers) {
  std::string out = "HTTP/1.1 " + std::to_string(code) + " " + reason + "\r\n";
  out += "Server: connreqd\r\n";
  out += "Connection: close\r\n";
  out += "Content-Type: text/plain\r\n";
  out += "Content-Length: " + std::to_string(body.size()) + "\r\n";
  if (!extra_headers.empty()) out += extra_headers;
  out += "\r\n";
  out += body;
  return out;
}

}  // namespace travu
