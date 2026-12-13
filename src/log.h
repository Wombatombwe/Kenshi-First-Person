#pragma once

#include <string>

namespace kfpc {

void log_open(const std::wstring& path);
void log_info(const std::string& message);
void log_warn(const std::string& message);
void log_error(const std::string& message);
void log_close();

}  // namespace kfpc
