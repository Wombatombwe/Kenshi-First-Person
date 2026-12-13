#include "config.h"
#include "integration.h"
#include "kfpc.h"
#include "log.h"
#include "version.h"

#include <sstream>

namespace {

struct Runtime {
  bool started = false;
  bool hooks_allowed = false;
  kfpc::Settings settings;
  kfpc::VersionResult version;
};

Runtime g_runtime;

std::string narrow(const std::wstring& s) {
  if (s.empty()) {
    return {};
  }
  const int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, nullptr, 0, nullptr, nullptr);
  if (n <= 1) {
    return {};
  }
  // Include the terminating NUL in the writable buffer, then remove it.
  std::string out(static_cast<size_t>(n), '\0');
  if (WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, out.data(), n, nullptr, nullptr) == 0) {
    return {};
  }
  out.pop_back();
  return out;
}

void start_plugin() {
  if (g_runtime.started) {
    return;
  }
  g_runtime.started = true;
  g_runtime.hooks_allowed = false;

  const std::wstring game_dir = kfpc::game_directory();
  const std::wstring log_dir = kfpc::join_path(game_dir, L"logs");
  CreateDirectoryW(log_dir.c_str(), nullptr);
  kfpc::log_open(kfpc::join_path(log_dir, L"KFPC.log"));

  kfpc::log_info(std::string(kfpc::kPluginName) + " " + kfpc::kPluginVersion +
                 " dllStartPlugin");
  kfpc::log_info("game_dir=" + narrow(game_dir));

  const std::wstring exe = kfpc::join_path(game_dir, L"kenshi_x64.exe");
  g_runtime.version = kfpc::identify_game(exe);

  std::ostringstream id;
  id << "exe present=" << (g_runtime.version.identity.present ? "1" : "0")
     << " size=" << g_runtime.version.identity.size
     << " timedate=" << g_runtime.version.identity.timedate
     << " SizeOfImage=" << g_runtime.version.identity.size_of_image
     << " sha256=" << g_runtime.version.identity.sha256
     << " gate=" << kfpc::gate_name(g_runtime.version.gate);
  if (g_runtime.version.known_name) {
    id << " name=" << g_runtime.version.known_name;
  }
  kfpc::log_info(id.str());

  g_runtime.settings = kfpc::load_settings(game_dir);
  if (!g_runtime.settings.file_found) {
    kfpc::log_warn("KFPC.ini not found; using defaults and leaving hooks disabled");
  } else {
    kfpc::log_info("config=" + narrow(g_runtime.settings.loaded_from));
  }

  if (g_runtime.version.gate != kfpc::VersionGate::Supported) {
    kfpc::log_error("unknown Kenshi build; hooks will stay disabled");
    return;
  }
  if (!kfpc::validate_1_0_68_integration_profile()) {
    kfpc::log_error("1.0.68 integration profile rejected; hooks will stay disabled");
    return;
  }
  if (!g_runtime.settings.file_found) {
    return;
  }
  if (!g_runtime.settings.enabled) {
    kfpc::log_warn("Enabled=0 in KFPC.ini; hooks stay disabled");
    return;
  }

  if (!kfpc::start_ogre_frame_observer()) {
    return;
  }

  // Stage 2 observer: the listener only confirms the OGRE frame callback.
  // Camera, input, movement, and combat state are not touched yet.
  g_runtime.hooks_allowed = true;
  kfpc::log_info("lifecycle ok; observation-only frame listener installed");
}

void stop_plugin() {
  if (!g_runtime.started) {
    return;
  }
  kfpc::stop_ogre_frame_observer();
  kfpc::log_info("dllStopPlugin");
  kfpc::log_close();
  g_runtime = Runtime{};
}

}  // namespace

extern "C" __declspec(dllexport) void dllStartPlugin() {
  start_plugin();
}

extern "C" __declspec(dllexport) void dllStopPlugin() {
  stop_plugin();
}

BOOL APIENTRY DllMain(HMODULE, DWORD reason, LPVOID) {
  if (reason == DLL_PROCESS_DETACH) {
    // OGRE normally calls dllStopPlugin first. Close the log if it did not.
    if (g_runtime.started) {
      kfpc::log_close();
    }
  }
  return TRUE;
}
