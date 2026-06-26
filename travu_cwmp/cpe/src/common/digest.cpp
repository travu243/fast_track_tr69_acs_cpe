#include "travu/digest.hpp"

#include "travu/string_util.hpp"

#include <openssl/md5.h>

#include <chrono>
#include <iomanip>
#include <random>
#include <sstream>

namespace travu {

std::string md5_hex(const std::string& input) {
  unsigned char digest[MD5_DIGEST_LENGTH];
  MD5(reinterpret_cast<const unsigned char*>(input.data()), input.size(), digest);
  std::ostringstream oss;
  for (unsigned char c : digest) {
    oss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(c);
  }
  return oss.str();
}

std::map<std::string, std::string> parse_digest_authorization(const std::string& header) {
  std::map<std::string, std::string> out;
  std::string h = header;
  auto pos = h.find("Digest ");
  if (pos != std::string::npos) h = h.substr(pos + 7);
  for (const auto& item : split(h, ',')) {
    auto eq = item.find('=');
    if (eq == std::string::npos) continue;
    std::string key = trim(item.substr(0, eq));
    std::string value = trim(item.substr(eq + 1));
    if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
      value = value.substr(1, value.size() - 2);
    }
    out[key] = value;
  }
  return out;
}

bool verify_http_digest(const std::string& authorization, const std::string& method,
                        const std::string& username, const std::string& password,
                        const std::string& realm) {
  auto fields = parse_digest_authorization(authorization);
  if (fields["username"] != username || fields["realm"] != realm) {
    return false;
  }
  std::string ha1 = md5_hex(username + ":" + realm + ":" + password);
  std::string ha2 = md5_hex(method + ":" + fields["uri"]);
  std::string expected;
  if (fields.count("qop")) {
    expected = md5_hex(ha1 + ":" + fields["nonce"] + ":" + fields["nc"] + ":" +
                       fields["cnonce"] + ":" + fields["qop"] + ":" + ha2);
  } else {
    expected = md5_hex(ha1 + ":" + fields["nonce"] + ":" + ha2);
  }
  return expected == fields["response"];
}

std::string make_nonce() {
  auto now = std::chrono::high_resolution_clock::now().time_since_epoch().count();
  std::random_device rd;
  return md5_hex(std::to_string(now) + ":" + std::to_string(rd()));
}

}  // namespace travu
