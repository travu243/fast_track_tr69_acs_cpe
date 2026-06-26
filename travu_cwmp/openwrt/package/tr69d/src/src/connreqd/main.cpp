#include "travu/config.hpp"
#include "travu/digest.hpp"
#include "travu/json.hpp"
#include "travu/log.hpp"
#include "travu/socket.hpp"
#include "travu/string_util.hpp"

#include <arpa/inet.h>
#include <cctype>
#include <csignal>
#include <cstring>
#include <netinet/in.h>
#include <sstream>
#include <sys/socket.h>
#include <unistd.h>

using namespace travu;

namespace {
bool stop_flag = false;
const std::string kRealm = "tr69d";

// Mark the Connection Request server for shutdown.
void on_signal(int) { stop_flag = true; }

// Parse HTTP headers into a lower-case key map for Digest verification.
std::map<std::string, std::string> parse_headers(const std::string& request) {
  std::map<std::string, std::string> headers;
  std::istringstream in(request);
  std::string line;
  std::getline(in, line);
  while (std::getline(in, line)) {
    line = trim(line);
    if (line.empty()) break;
    auto pos = line.find(':');
    if (pos == std::string::npos) continue;
    std::string key = line.substr(0, pos);
    std::string value = trim(line.substr(pos + 1));
    for (char& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    headers[key] = value;
  }
  return headers;
}

// Extract the HTTP method from the first request line; default to GET.
std::string request_method(const std::string& request) {
  std::istringstream in(request);
  std::string method;
  in >> method;
  return method.empty() ? "GET" : method;
}

// Notify tr69d to start a CWMP session with event "6 CONNECTION REQUEST".
bool trigger_tr69d(const AppConfig& cfg) {
  std::string req = "{\"op\":\"trigger\",\"event\":\"6 CONNECTION REQUEST\"}";
  std::string resp = unix_socket_request(cfg.tr69d_socket, req, 3);
  return json_get_string(resp, "ok") == "1";
}
}  // namespace

// Run the inbound HTTP Digest server that ACS calls for Connection Request.
int main() {
  std::signal(SIGINT, on_signal);
  std::signal(SIGTERM, on_signal);

  AppConfig cfg = load_app_config();
  log_info("connreqd starting on 0.0.0.0:" + std::to_string(cfg.connection_request_port));

  int server = socket(AF_INET, SOCK_STREAM, 0);
  if (server < 0) {
    log_error("socket failed");
    return 1;
  }
  int yes = 1;
  setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons(static_cast<uint16_t>(cfg.connection_request_port));
  if (bind(server, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
    log_error("bind failed for connreqd");
    close(server);
    return 2;
  }
  if (listen(server, 16) < 0) {
    log_error("listen failed for connreqd");
    close(server);
    return 3;
  }

  while (!stop_flag) {
    int client = accept(server, nullptr, nullptr);
    if (client < 0) continue;
    char buf[4096] = {0};
    ssize_t n = read(client, buf, sizeof(buf) - 1);
    std::string request(buf, n > 0 ? static_cast<size_t>(n) : 0);
    auto headers = parse_headers(request);
    std::string method = request_method(request);
    AppConfig live_cfg = load_app_config();

    bool authorized = false;
    if (auto it = headers.find("authorization"); it != headers.end()) {
      authorized = verify_http_digest(it->second, method, live_cfg.connection_request_username,
                                      live_cfg.connection_request_password, kRealm);
    }

    std::string response;
    if (!authorized) {
      std::string nonce = make_nonce();
      std::string hdr = "WWW-Authenticate: Digest realm=\"" + kRealm + "\", nonce=\"" + nonce +
                        "\", algorithm=MD5, qop=\"auth\"\r\n";
      response = http_status(401, "Unauthorized", "authorization required\n", hdr);
    } else {
      bool ok = trigger_tr69d(live_cfg);
      response = http_status(ok ? 200 : 503, ok ? "OK" : "Service Unavailable",
                             ok ? "cwmp session triggered\n" : "tr69d trigger failed\n");
    }
    (void)write(client, response.data(), response.size());
    close(client);
  }

  close(server);
  log_info("connreqd stopped");
  return 0;
}
