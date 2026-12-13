#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdint>
#include <string>

namespace kfpc {

constexpr const char* kPluginName = "KFPC";
constexpr const char* kPluginVersion = "0.4.0-stage3-first-person-camera";

std::wstring module_directory();
std::wstring game_directory();
std::wstring join_path(const std::wstring& a, const std::wstring& b);

}  // namespace kfpc
