#include "travu/http_client.hpp"

#include <curl/curl.h>

#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <unistd.h>

namespace travu {
namespace {

size_t write_string_cb(char* ptr, size_t size, size_t nmemb, void* userdata) {
  auto* out = static_cast<std::string*>(userdata);
  out->append(ptr, size * nmemb);
  return size * nmemb;
}

size_t write_file_cb(char* ptr, size_t size, size_t nmemb, void* userdata) {
  auto* out = static_cast<FILE*>(userdata);
  return fwrite(ptr, size, nmemb, out);
}

void apply_common(CURL* curl, bool tls_verify, const std::string& ca_cert,
                  const std::string& username, const std::string& password,
                  const std::string& cookie_file) {
  curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
  curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60L);
  curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
  curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, tls_verify ? 1L : 0L);
  curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, tls_verify ? 2L : 0L);
  if (!ca_cert.empty()) {
    curl_easy_setopt(curl, CURLOPT_CAINFO, ca_cert.c_str());
  }
  if (!username.empty()) {
    curl_easy_setopt(curl, CURLOPT_HTTPAUTH, CURLAUTH_DIGEST | CURLAUTH_BASIC);
    curl_easy_setopt(curl, CURLOPT_USERNAME, username.c_str());
    curl_easy_setopt(curl, CURLOPT_PASSWORD, password.c_str());
  }
  if (!cookie_file.empty()) {
    curl_easy_setopt(curl, CURLOPT_COOKIEFILE, cookie_file.c_str());
    curl_easy_setopt(curl, CURLOPT_COOKIEJAR, cookie_file.c_str());
  }
}

}  // namespace

HttpClient::HttpClient() { curl_global_init(CURL_GLOBAL_DEFAULT); }
HttpClient::~HttpClient() { curl_global_cleanup(); }

void HttpClient::set_tls_verify(bool verify) { tls_verify_ = verify; }
void HttpClient::set_ca_cert(const std::string& path) { ca_cert_ = path; }
void HttpClient::set_digest_auth(const std::string& username, const std::string& password) {
  username_ = username;
  password_ = password;
}
void HttpClient::enable_cookies() {
  if (!cookie_file_.empty()) return;
  auto now = std::chrono::steady_clock::now().time_since_epoch().count();
  std::ostringstream out;
  out << "/tmp/travu-cwmp-cookies-" << getpid() << "-" << now << ".txt";
  cookie_file_ = out.str();
}

HttpResponse HttpClient::post(const std::string& url, const std::string& body,
                              const std::map<std::string, std::string>& headers) {
  HttpResponse response;
  CURL* curl = curl_easy_init();
  if (!curl) {
    response.error = "curl_easy_init failed";
    return response;
  }
  struct curl_slist* header_list = nullptr;
  header_list = curl_slist_append(header_list, "Content-Type: text/xml; charset=\"utf-8\"");
  for (const auto& [k, v] : headers) {
    std::string h = k + ": " + v;
    header_list = curl_slist_append(header_list, h.c_str());
  }
  std::string response_body;
  char error_buf[CURL_ERROR_SIZE] = {0};
  apply_common(curl, tls_verify_, ca_cert_, username_, password_, cookie_file_);
  curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
  curl_easy_setopt(curl, CURLOPT_POST, 1L);
  curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.data());
  curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
  curl_easy_setopt(curl, CURLOPT_HTTPHEADER, header_list);
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_string_cb);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_body);
  curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, error_buf);
  CURLcode rc = curl_easy_perform(curl);
  if (rc != CURLE_OK) {
    response.error = error_buf[0] ? error_buf : curl_easy_strerror(rc);
  }
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response.status);
  response.body = std::move(response_body);
  curl_slist_free_all(header_list);
  curl_easy_cleanup(curl);
  return response;
}

HttpResponse HttpClient::get(const std::string& url) {
  HttpResponse response;
  CURL* curl = curl_easy_init();
  if (!curl) {
    response.error = "curl_easy_init failed";
    return response;
  }
  std::string response_body;
  char error_buf[CURL_ERROR_SIZE] = {0};
  apply_common(curl, tls_verify_, ca_cert_, username_, password_, cookie_file_);
  curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_string_cb);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_body);
  curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, error_buf);
  CURLcode rc = curl_easy_perform(curl);
  if (rc != CURLE_OK) {
    response.error = error_buf[0] ? error_buf : curl_easy_strerror(rc);
  }
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response.status);
  response.body = std::move(response_body);
  curl_easy_cleanup(curl);
  return response;
}

HttpResponse HttpClient::download(const std::string& url, const std::string& output_path) {
  HttpResponse response;
  CURL* curl = curl_easy_init();
  if (!curl) {
    response.error = "curl_easy_init failed";
    return response;
  }
  FILE* file = fopen(output_path.c_str(), "wb");
  if (!file) {
    response.error = "cannot open output file";
    curl_easy_cleanup(curl);
    return response;
  }
  char error_buf[CURL_ERROR_SIZE] = {0};
  apply_common(curl, tls_verify_, ca_cert_, username_, password_, cookie_file_);
  curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_file_cb);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, file);
  curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, error_buf);
  CURLcode rc = curl_easy_perform(curl);
  fclose(file);
  if (rc != CURLE_OK) {
    response.error = error_buf[0] ? error_buf : curl_easy_strerror(rc);
  }
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response.status);
  curl_easy_cleanup(curl);
  return response;
}

}  // namespace travu
