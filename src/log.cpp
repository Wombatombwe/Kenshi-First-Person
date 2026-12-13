#include "log.h"

#include <windows.h>

#include <fstream>
#include <mutex>

namespace kfpc {
namespace {

std::mutex g_mutex;
std::ofstream g_file;
bool g_open = false;

std::string timestamp() {
  SYSTEMTIME st{};
  GetLocalTime(&st);
  char out[32];
  snprintf(out, sizeof(out), "%04u-%02u-%02u %02u:%02u:%02u",
           st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
  return out;
}

void write_line(const char* level, const std::string& message) {
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_open) {
    return;
  }
  g_file << timestamp() << " [" << level << "] " << message << "\n";
  g_file.flush();
}

}  // namespace

void log_open(const std::wstring& path) {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_file.open(path, std::ios::out | std::ios::app);
  g_open = g_file.is_open();
  if (g_open) {
    g_file << "\n----- KFPC session -----\n";
    g_file.flush();
  }
}

void log_info(const std::string& message) { write_line("INFO", message); }
void log_warn(const std::string& message) { write_line("WARN", message); }
void log_error(const std::string& message) { write_line("ERROR", message); }

void log_close() {
  std::lock_guard<std::mutex> lock(g_mutex);
  if (g_open) {
    g_file.flush();
    g_file.close();
    g_open = false;
  }
}

}  // namespace kfpc
