#pragma once

#include <cstdint>
#include <string>

namespace kfpc {

enum class VersionGate {
  Supported,
  Unknown,
};

struct ExeIdentity {
  bool present = false;
  uint64_t size = 0;
  uint32_t timedate = 0;
  uint32_t size_of_image = 0;
  std::string sha256;
  std::string label;
};

struct VersionResult {
  VersionGate gate = VersionGate::Unknown;
  ExeIdentity identity;
  const char* known_name = nullptr;
};

VersionResult identify_game(const std::wstring& exe_path);
const char* gate_name(VersionGate gate);

}  // namespace kfpc
