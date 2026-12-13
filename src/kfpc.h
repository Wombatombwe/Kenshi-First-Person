#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdint>
#include <string>

namespace kfpc {

constexpr const char* kPluginName = "KFPC";
constexpr const char* kPluginVersion = "0.3.2-stage2-camera-probe";

std::wstring module_directory();
std::wstring game_directory();
std::wstring join_path(const std::wstring& a, const std::wstring& b);

}  // namespace kfpc
