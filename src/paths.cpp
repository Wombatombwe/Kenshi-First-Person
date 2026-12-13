#include "kfpc.h"

namespace kfpc {
namespace {

HMODULE self_module() {
  HMODULE module = nullptr;
  GetModuleHandleExW(
      GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
      reinterpret_cast<LPCWSTR>(&self_module),
      &module);
  return module;
}

std::wstring parent_directory(std::wstring path) {
  while (!path.empty() && (path.back() == L'\\' || path.back() == L'/')) {
    path.pop_back();
  }
  const auto slash = path.find_last_of(L"\\/");
  if (slash == std::wstring::npos) {
    return L".";
  }
  return path.substr(0, slash);
}

}  // namespace

std::wstring join_path(const std::wstring& a, const std::wstring& b) {
  if (a.empty()) {
    return b;
  }
  if (a.back() == L'\\' || a.back() == L'/') {
    return a + b;
  }
  return a + L"\\" + b;
}

std::wstring module_directory() {
  wchar_t buf[MAX_PATH]{};
  const DWORD n = GetModuleFileNameW(self_module(), buf, MAX_PATH);
  if (n == 0 || n >= MAX_PATH) {
    return L".";
  }
  return parent_directory(buf);
}

std::wstring game_directory() {
  // OGRE PluginFolder=. so the DLL lives in the Kenshi root next to kenshi_x64.exe.
  return module_directory();
}

}  // namespace kfpc
