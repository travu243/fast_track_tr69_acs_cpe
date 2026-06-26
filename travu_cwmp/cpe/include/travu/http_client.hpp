#pragma once

#include <map>
#include <string>

namespace travu {

struct HttpResponse {
  long status = 0;
  std::string body;
  std::string error;
};

class HttpClient {
 public:
  HttpClient();
  ~HttpClient();

  void set_tls_verify(bool verify);
  void set_ca_cert(const std::string& path);
  void set_digest_auth(const std::string& username, const std::string& password);
  void enable_cookies();

  HttpResponse post(const std::string& url, const std::string& body,
                    const std::map<std::string, std::string>& headers = {});
  HttpResponse get(const std::string& url);
  HttpResponse download(const std::string& url, const std::string& output_path);

 private:
  bool tls_verify_ = false;
  std::string ca_cert_;
  std::string username_;
  std::string password_;
  std::string cookie_file_;
};

}  // namespace travu
