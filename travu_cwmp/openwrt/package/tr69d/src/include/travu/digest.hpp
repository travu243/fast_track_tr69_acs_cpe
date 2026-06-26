#pragma once

#include <map>
#include <string>

namespace travu {

std::string md5_hex(const std::string& input);
std::map<std::string, std::string> parse_digest_authorization(const std::string& header);
bool verify_http_digest(const std::string& authorization, const std::string& method,
                        const std::string& username, const std::string& password,
                        const std::string& realm);
std::string make_nonce();

}  // namespace travu
