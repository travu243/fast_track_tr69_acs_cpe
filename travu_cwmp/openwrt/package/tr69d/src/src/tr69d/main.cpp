#include "travu/config.hpp"
#include "travu/http_client.hpp"
#include "travu/json.hpp"
#include "travu/log.hpp"
#include "travu/socket.hpp"
#include "travu/soap.hpp"
#include "travu/string_util.hpp"
#include "travu/transformer_client.hpp"

#include <condition_variable>
#include <csignal>
#include <deque>
#include <fstream>
#include <iostream>
#include <mutex>
#include <optional>
#include <sstream>
#include <thread>

using namespace travu;

namespace {

struct PendingSession {
  std::vector<std::string> events;
  std::optional<TransferResult> transfer;
};

bool stop_flag = false;
std::mutex queue_mutex;
std::condition_variable queue_cv;
std::deque<PendingSession> queue;

// Stop the daemon and wake any thread waiting for queued CWMP sessions.
void on_signal(int) {
  stop_flag = true;
  queue_cv.notify_all();
}

// Add a CWMP session request to the in-process queue.
void push_session(PendingSession session) {
  {
    std::lock_guard<std::mutex> lock(queue_mutex);
    queue.push_back(std::move(session));
  }
  queue_cv.notify_all();
}

// Pick the ACS URL that matches the configured HTTP/HTTPS transport mode.
std::string active_acs_url(const AppConfig& cfg) {
  return cfg.acs_transport == "http" ? cfg.acs_url_http : cfg.acs_url_https;
}

// Check whether a marker/config file already exists on disk.
bool file_exists(const std::string& path) {
  std::ifstream in(path);
  return in.good();
}

// Create a marker file or update its mtime without changing content.
void touch_file(const std::string& path) {
  std::ofstream out(path, std::ios::app);
  out << "";
}

// Join strings for human-readable log messages.
std::string join_strings(const std::vector<std::string>& values, const std::string& sep) {
  std::ostringstream out;
  for (size_t i = 0; i < values.size(); ++i) {
    if (i) out << sep;
    out << values[i];
  }
  return out.str();
}

// Format SetParameterValues pairs for concise RPC logging.
std::string quoted_param_pairs(const std::map<std::string, std::string>& values) {
  std::ostringstream out;
  size_t i = 0;
  for (const auto& [path, value] : values) {
    if (i++) out << ", ";
    out << path << "='" << value << "'";
  }
  return out.str();
}

// Emit every returned data model value in a consistent log format.
void log_parameter_values(const std::string& prefix,
                          const std::map<std::string, Parameter>& values) {
  for (const auto& [_, p] : values) {
    log_info(prefix + " " + p.path + "='" + p.value + "' type=" + p.type +
             " writable=" + (p.writable ? "1" : "0"));
  }
}

// Run a CWMP Download RPC in the background and queue TransferComplete.
void async_download(AppConfig cfg, RpcRequest req) {
  if (req.delay_seconds > 0) {
    std::this_thread::sleep_for(std::chrono::seconds(req.delay_seconds));
  }
  TransferResult result;
  result.command_key = req.command_key;
  result.start_time = now_iso8601();
  HttpClient client;
  client.set_tls_verify(cfg.tls_verify);
  if (cfg.tls_verify) client.set_ca_cert(cfg.ca_cert);
  if (!req.username.empty()) client.set_digest_auth(req.username, req.password);
  std::string output = "/tmp/travu-download-" + std::to_string(std::time(nullptr)) + ".bin";
  log_info("RPC Download action url=" + req.url + " output=" + output +
           " fileType='" + req.file_type + "' commandKey='" + req.command_key + "'");
  auto resp = client.download(req.url, output);
  result.complete_time = now_iso8601();
  if (!resp.error.empty() || resp.status >= 400 || resp.status == 0) {
    result.fault_code = 9010;
    result.fault_string = resp.error.empty() ? "Download failed with HTTP " + std::to_string(resp.status)
                                             : resp.error;
  }
  log_info("Download completed commandKey=" + req.command_key + " fault=" +
           std::to_string(result.fault_code));
  push_session({{"7 TRANSFER COMPLETE"}, result});
}

// Execute one ACS RPC by delegating data model work to transformer when needed.
std::string handle_rpc(const AppConfig& cfg, TransformerClient& transformer, const RpcRequest& req) {
  log_info("ACS->CPE RPC method=" + req.method + " id=" + req.id);
  if (req.method == "GetParameterValues") {
    log_info("RPC GetParameterValues request parameterNames=[" +
             join_strings(req.parameter_names, ",") + "]");
    auto values = transformer.get(req.parameter_names);
    log_parameter_values("RPC GetParameterValues response", values);
    return build_get_parameter_values_response(req.id, values);
  }
  if (req.method == "GetParameterNames") {
    std::vector<std::string> paths;
    if (!req.parameter_path.empty()) paths.push_back(req.parameter_path);
    log_info("RPC GetParameterNames request parameterPath='" + req.parameter_path +
             "' nextLevel=" + (req.next_level ? "1" : "0"));
    auto values = transformer.get(paths);
    log_info("RPC GetParameterNames response candidate_count=" + std::to_string(values.size()));
    return build_get_parameter_names_response(req.id, values, req.parameter_path, req.next_level);
  }
  if (req.method == "SetParameterValues") {
    log_info("RPC SetParameterValues request " + quoted_param_pairs(req.parameter_values));
    std::string error;
    if (!transformer.set(req.parameter_values, &error)) {
      log_warn("RPC SetParameterValues fault error='" + error + "'");
      return build_fault_response(req.id, "SetParameterValues", 9003, error);
    }
    log_info("RPC SetParameterValues response Status=0");
    return build_set_parameter_values_response(req.id, 0);
  }
  if (req.method == "Reboot") {
    log_info("RPC Reboot request commandKey='" + req.command_key + "' action=" +
             (cfg.allow_real_reboot ? "real-reboot" : "simulate"));
    std::string response = build_reboot_response(req.id);
    std::thread([cfg, key = req.command_key]() {
      std::this_thread::sleep_for(std::chrono::seconds(2));
      push_session({{"M Reboot"}, std::nullopt});
      if (cfg.allow_real_reboot) {
        run_command("reboot");
      } else {
        log_warn("Simulated reboot only; set allow_real_reboot=1 to execute reboot");
      }
      (void)key;
    }).detach();
    return response;
  }
  if (req.method == "Download") {
    log_info("RPC Download request commandKey='" + req.command_key + "' fileType='" +
             req.file_type + "' url=" + req.url + " delaySeconds=" +
             std::to_string(req.delay_seconds));
    std::thread(async_download, cfg, req).detach();
    return build_download_response(req.id, 1, now_iso8601(), "0001-01-01T00:00:00Z");
  }
  if (req.method == "ScheduleInform") {
    log_info("RPC ScheduleInform request -> queue event '2 PERIODIC'");
    push_session({{"2 PERIODIC"}, std::nullopt});
    return build_empty_envelope(req.id);
  }
  return build_fault_response(req.id, req.method, 9000, "Unsupported method");
}

// Perform one complete CWMP session: Inform, optional TransferComplete, and ACS RPC loop.
bool run_session(const AppConfig& cfg, TransformerClient& transformer, const PendingSession& pending) {
  HttpClient client;
  client.enable_cookies();
  client.set_tls_verify(cfg.tls_verify);
  if (cfg.tls_verify) client.set_ca_cert(cfg.ca_cert);
  if (!cfg.acs_username.empty()) client.set_digest_auth(cfg.acs_username, cfg.acs_password);

  const std::string url = active_acs_url(cfg);
  auto inform_params = transformer.list(true);
  log_info("CWMP session start transport=" + cfg.acs_transport + " acs_url=" + url +
           " events=[" + join_strings(pending.events, ",") + "]");
  log_info("CPE->ACS Inform events=[" + join_strings(pending.events, ",") +
           "] parameter_count=" + std::to_string(inform_params.size()));
  auto inform_xml = build_inform(pending.events, inform_params, 0);
  auto response = client.post(url, inform_xml, {{"SOAPAction", "\"\""}});
  if (!response.error.empty() || response.status >= 400 || response.status == 0) {
    log_error("Inform failed status=" + std::to_string(response.status) + " error=" + response.error);
    return false;
  }
  log_info("ACS->CPE InformResponse status=" + std::to_string(response.status));

  if (pending.transfer) {
    log_info("CPE->ACS TransferComplete commandKey='" + pending.transfer->command_key +
             "' faultCode=" + std::to_string(pending.transfer->fault_code) +
             " faultString='" + pending.transfer->fault_string + "'");
    response = client.post(url, build_transfer_complete("transfer-" + std::to_string(std::time(nullptr)),
                                                        *pending.transfer),
                           {{"SOAPAction", "\"\""}});
    if (!response.error.empty() || response.status >= 400 || response.status == 0) {
      log_error("TransferComplete failed status=" + std::to_string(response.status) +
                " error=" + response.error);
      return false;
    }
  }

  log_info("CPE->ACS empty POST polling for ACS RPC");
  response = client.post(url, "", {{"SOAPAction", "\"\""}});
  for (int step = 0; step < 16 && !stop_flag; ++step) {
    if (!response.error.empty() || response.status >= 400) {
      log_error("CWMP POST failed status=" + std::to_string(response.status) + " error=" +
                response.error);
      return false;
    }
    if (is_empty_response(response.body)) {
      log_info("ACS->CPE empty response; no RPC pending; CWMP session closed by ACS");
      return true;
    }
    auto rpc = parse_rpc_request(response.body);
    if (!rpc) {
      log_info("No ACS RPC in response; closing session");
      return true;
    }
    std::string reply = handle_rpc(cfg, transformer, *rpc);
    response = client.post(url, reply, {{"SOAPAction", "\"\""}});
  }
  return true;
}

// Start the local Unix socket used by connreqd and tr69d CLI triggers.
void start_trigger_socket(const AppConfig& cfg) {
  std::thread([cfg]() {
    auto handler = [](const std::string& request) -> std::string {
      std::string op = json_get_string(request, "op");
      std::string event = json_get_string(request, "event");
      auto events = json_get_string_array(request, "events");
      if (events.empty() && !event.empty()) events.push_back(event);
      if (op == "trigger" && !events.empty()) {
        push_session({events, std::nullopt});
        return "{\"ok\":\"1\"}";
      }
      return "{\"ok\":\"0\",\"error\":\"unknown request\"}";
    };
    serve_unix_socket(cfg.tr69d_socket, handler, &stop_flag);
  }).detach();
}

// Periodically queue a "2 PERIODIC" session while the daemon is running.
void start_periodic_timer(int interval_seconds) {
  std::thread([interval_seconds]() {
    while (!stop_flag) {
      std::this_thread::sleep_for(std::chrono::seconds(interval_seconds));
      if (!stop_flag) push_session({{"2 PERIODIC"}, std::nullopt});
    }
  }).detach();
}

// Ask an already-running tr69d daemon to queue one or more CWMP events.
int trigger_running_daemon(const AppConfig& cfg, const std::vector<std::string>& events) {
  std::string req = "{\"op\":\"trigger\",\"events\":" + json_array(events) + "}";
  std::string resp = unix_socket_request(cfg.tr69d_socket, req, 3);
  if (json_get_string(resp, "ok") == "1") {
    std::cout << "queued events=[" << join_strings(events, ",") << "]\n";
    return 0;
  }
  std::string error = json_get_string(resp, "error");
  if (error.empty()) error = "tr69d daemon is not responding";
  std::cerr << error << "\n";
  return 1;
}

// Print supported one-shot trigger commands for the tr69d CLI.
void print_usage() {
  std::cout << "usage: tr69d [options]\n"
            << "  -b, --bootstrap      queue 0 BOOTSTRAP and 1 BOOT Inform events\n"
            << "  -p, --periodic       queue 2 PERIODIC Inform event\n"
            << "  -c, --connection     queue 6 CONNECTION REQUEST Inform event\n"
            << "  -e, --event EVENT    queue a custom CWMP event code\n";
}

}  // namespace

// Run as either a long-lived CWMP daemon or a small CLI that triggers the daemon.
int main(int argc, char** argv) {
  std::signal(SIGINT, on_signal);
  std::signal(SIGTERM, on_signal);

  AppConfig cfg = load_app_config();
  if (argc > 1) {
    std::string arg = argv[1];
    if (arg == "-h" || arg == "--help") {
      print_usage();
      return 0;
    }
    if (arg == "-b" || arg == "--bootstrap") {
      return trigger_running_daemon(cfg, {"0 BOOTSTRAP", "1 BOOT"});
    }
    if (arg == "-p" || arg == "--periodic") {
      return trigger_running_daemon(cfg, {"2 PERIODIC"});
    }
    if (arg == "-c" || arg == "--connection") {
      return trigger_running_daemon(cfg, {"6 CONNECTION REQUEST"});
    }
    if ((arg == "-e" || arg == "--event") && argc > 2) {
      return trigger_running_daemon(cfg, {argv[2]});
    }
    print_usage();
    return 2;
  }

  ensure_directory(cfg.run_dir);
  TransformerClient transformer(cfg.transformer_socket);

  log_info("tr69d starting, transport=" + cfg.acs_transport);
  start_trigger_socket(cfg);
  if (cfg.periodic_enable) {
    start_periodic_timer(cfg.periodic_interval);
  } else {
    log_info("Periodic Inform disabled by Device.ManagementServer.PeriodicInformEnable");
  }

  const std::string bootstrap_marker = "/etc/travu_bootstrapped";
  if (!file_exists(bootstrap_marker)) {
    push_session({{"0 BOOTSTRAP", "1 BOOT"}, std::nullopt});
  } else {
    push_session({{"1 BOOT"}, std::nullopt});
  }

  while (!stop_flag) {
    PendingSession pending;
    {
      std::unique_lock<std::mutex> lock(queue_mutex);
      queue_cv.wait(lock, [] { return stop_flag || !queue.empty(); });
      if (stop_flag) break;
      pending = std::move(queue.front());
      queue.pop_front();
    }
    bool ok = run_session(cfg, transformer, pending);
    if (ok) {
      for (const auto& event : pending.events) {
        if (event == "0 BOOTSTRAP") touch_file(bootstrap_marker);
      }
    } else {
      log_warn("Session failed; retrying same event set in 30 seconds");
      std::thread([pending]() {
        std::this_thread::sleep_for(std::chrono::seconds(30));
        push_session(pending);
      }).detach();
    }
  }

  log_info("tr69d stopped");
  return 0;
}
