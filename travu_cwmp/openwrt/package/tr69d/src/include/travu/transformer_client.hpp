#pragma once

#include "travu/config.hpp"

#include <map>
#include <string>
#include <vector>

namespace travu {

class TransformerClient {
 public:
  explicit TransformerClient(std::string socket_path);

  std::map<std::string, Parameter> get(const std::vector<std::string>& paths);
  bool set(const std::map<std::string, std::string>& values, std::string* error = nullptr);
  std::vector<Parameter> list(bool inform_only);

 private:
  std::string socket_path_;
};

}  // namespace travu
