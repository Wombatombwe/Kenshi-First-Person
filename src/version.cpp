#include "version.h"

#include <windows.h>
#include <bcrypt.h>

#include <fstream>
#include <iomanip>
#include <sstream>
#include <vector>

#pragma comment(lib, "bcrypt.lib")

namespace kfpc {
namespace {

struct KnownBuild {
  const char* name;
  uint64_t size;
  uint32_t timedate;
  uint32_t size_of_image;
  const char* sha256;
};

// Measured from the local Steam install. Do not add guessed builds.
constexpr KnownBuild kKnown[] = {
    {
        "1.0.68 Steam build 13871665",
        36718592ull,
        1711461789u,
        36884480u,
        "A596AB4E407C67B58599C54FFB32DC1BF2B64510CDEBD3FA9359EF05A576AEB1",
    },
};

bool read_pe(const std::wstring& path, ExeIdentity& out) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    return false;
  }
  in.seekg(0, std::ios::end);
  const std::streamoff file_size = in.tellg();
  if (file_size < 0) {
    return false;
  }
  out.size = static_cast<uint64_t>(file_size);
  if (out.size < 0x40) {
    return false;
  }
  in.seekg(0, std::ios::beg);
  if (!in) {
    return false;
  }

  std::vector<char> header(4096);
  in.read(header.data(), static_cast<std::streamsize>(header.size()));
  const auto n = static_cast<size_t>(in.gcount());
  if (n < 0x40) {
    return false;
  }

  const auto u16 = [&](size_t off) -> uint16_t {
    return static_cast<uint16_t>(static_cast<unsigned char>(header[off]) |
                                 (static_cast<unsigned char>(header[off + 1]) << 8));
  };
  const auto u32 = [&](size_t off) -> uint32_t {
    return static_cast<uint32_t>(static_cast<unsigned char>(header[off]) |
                                 (static_cast<unsigned char>(header[off + 1]) << 8) |
                                 (static_cast<unsigned char>(header[off + 2]) << 16) |
                                 (static_cast<unsigned char>(header[off + 3]) << 24));
  };

  if (u16(0) != 0x5A4D) {
    return false;
  }
  const uint32_t pe = u32(0x3C);
  if (static_cast<size_t>(pe) > n || n - static_cast<size_t>(pe) < 88) {
    return false;
  }
  if (u32(pe) != 0x00004550) {
    return false;
  }
  out.timedate = u32(pe + 8);
  const uint16_t opt_magic = u16(pe + 24);
  if (opt_magic != 0x20B) {
    return false;
  }
  out.size_of_image = u32(pe + 24 + 56);
  out.present = true;
  return true;
}

std::string sha256_file(const std::wstring& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    return {};
  }

  BCRYPT_ALG_HANDLE alg = nullptr;
  BCRYPT_HASH_HANDLE hash = nullptr;
  if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) {
    return {};
  }

  DWORD obj_len = 0;
  DWORD dummy = 0;
  if (BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&obj_len),
                        sizeof(obj_len), &dummy, 0) != 0) {
    BCryptCloseAlgorithmProvider(alg, 0);
    return {};
  }

  std::vector<UCHAR> obj(obj_len);
  if (BCryptCreateHash(alg, &hash, obj.data(), obj_len, nullptr, 0, 0) != 0) {
    BCryptCloseAlgorithmProvider(alg, 0);
    return {};
  }

  std::vector<char> buf(1 << 16);
  while (in) {
    in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
    const auto got = static_cast<ULONG>(in.gcount());
    if (got == 0) {
      if (!in.eof()) {
        BCryptDestroyHash(hash);
        BCryptCloseAlgorithmProvider(alg, 0);
        return {};
      }
      break;
    }
    if (BCryptHashData(hash, reinterpret_cast<PUCHAR>(buf.data()), got, 0) != 0) {
      BCryptDestroyHash(hash);
      BCryptCloseAlgorithmProvider(alg, 0);
      return {};
    }
  }
  if (in.bad()) {
    BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(alg, 0);
    return {};
  }

  UCHAR digest[32]{};
  const NTSTATUS st = BCryptFinishHash(hash, digest, sizeof(digest), 0);
  BCryptDestroyHash(hash);
  BCryptCloseAlgorithmProvider(alg, 0);
  if (st != 0) {
    return {};
  }

  std::ostringstream oss;
  oss << std::hex << std::uppercase << std::setfill('0');
  for (unsigned char b : digest) {
    oss << std::setw(2) << static_cast<int>(b);
  }
  return oss.str();
}

}  // namespace

const char* gate_name(VersionGate gate) {
  switch (gate) {
    case VersionGate::Supported:
      return "supported";
    case VersionGate::Unknown:
    default:
      return "unknown";
  }
}

VersionResult identify_game(const std::wstring& exe_path) {
  VersionResult result;
  if (!read_pe(exe_path, result.identity)) {
    return result;
  }
  result.identity.sha256 = sha256_file(exe_path);

  for (const auto& known : kKnown) {
    const bool match = !result.identity.sha256.empty() &&
                       result.identity.size == known.size &&
                       result.identity.timedate == known.timedate &&
                       result.identity.size_of_image == known.size_of_image &&
                       result.identity.sha256 == known.sha256;
    if (match) {
      result.gate = VersionGate::Supported;
      result.known_name = known.name;
      result.identity.label = known.name;
      return result;
    }
  }

  result.identity.label = "unrecognized kenshi_x64.exe";
  return result;
}

}  // namespace kfpc
