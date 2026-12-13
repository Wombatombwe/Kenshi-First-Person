#include "config.h"

#include "kfpc.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>

namespace kfpc {
namespace {

std::string trim(std::string s) {
  auto not_space = [](unsigned char c) { return !std::isspace(c); };
  s.erase(s.begin(), std::find_if(s.begin(), s.end(), not_space));
  s.erase(std::find_if(s.rbegin(), s.rend(), not_space).base(), s.end());
  return s;
}

std::string to_lower(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return s;
}

bool parse_bool(const std::string& value, bool fallback) {
  const std::string v = to_lower(trim(value));
  if (v == "1" || v == "true" || v == "yes" || v == "on") {
    return true;
  }
  if (v == "0" || v == "false" || v == "no" || v == "off") {
    return false;
  }
  return fallback;
}

float parse_float(const std::string& value, float fallback) {
  try {
    const std::string normalized = trim(value);
    size_t parsed = 0;
    const float result = std::stof(normalized, &parsed);
    if (parsed != normalized.size() || !std::isfinite(result)) {
      return fallback;
    }
    return result;
  } catch (...) {
    return fallback;
  }
}

using Table = std::map<std::string, std::map<std::string, std::string>>;

Table parse_ini(const std::wstring& path) {
  Table table;
  std::ifstream in(path);
  if (!in) {
    return table;
  }
  std::string section;
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    line = trim(line);
    if (line.empty() || line[0] == '#' || line[0] == ';') {
      continue;
    }
    if (line.front() == '[' && line.back() == ']') {
      section = to_lower(trim(line.substr(1, line.size() - 2)));
      continue;
    }
    const auto eq = line.find('=');
    if (eq == std::string::npos || section.empty()) {
      continue;
    }
    const std::string key = to_lower(trim(line.substr(0, eq)));
    const std::string value = trim(line.substr(eq + 1));
    table[section][key] = value;
  }
  return table;
}

const std::string* get(const Table& table, const char* section, const char* key) {
  const auto s = table.find(section);
  if (s == table.end()) {
    return nullptr;
  }
  const auto k = s->second.find(key);
  if (k == s->second.end()) {
    return nullptr;
  }
  return &k->second;
}

void apply_bool(const Table& table, const char* section, const char* key, bool& field) {
  if (const auto* v = get(table, section, key)) {
    field = parse_bool(*v, field);
  }
}

void apply_float(const Table& table, const char* section, const char* key, float& field) {
  if (const auto* v = get(table, section, key)) {
    field = parse_float(*v, field);
  }
}

void apply_string(const Table& table, const char* section, const char* key, std::string& field) {
  if (const auto* v = get(table, section, key)) {
    field = *v;
  }
}

}  // namespace

Settings load_settings(const std::wstring& game_dir) {
  Settings s;
  const std::wstring candidates[] = {
      join_path(game_dir, L"KFPC.ini"),
      join_path(join_path(game_dir, L"kfpc"), L"KFPC.ini"),
  };

  Table table;
  for (const auto& path : candidates) {
    table = parse_ini(path);
    if (!table.empty()) {
      s.file_found = true;
      s.loaded_from = path;
      break;
    }
    std::ifstream probe(path);
    if (probe) {
      s.file_found = true;
      s.loaded_from = path;
      break;
    }
  }

  apply_bool(table, "kfpc", "enabled", s.enabled);
  apply_bool(table, "kfpc", "firstpersonenabled", s.first_person_enabled);
  apply_bool(table, "kfpc", "thirdpersonenabled", s.third_person_enabled);
  apply_bool(table, "kfpc", "directcontrolenabled", s.direct_control_enabled);

  apply_float(table, "camera", "fov", s.fov);
  apply_float(table, "camera", "mousesensitivity", s.mouse_sensitivity);
  apply_bool(table, "camera", "inverty", s.invert_y);
  apply_bool(table, "camera", "hideheadinfirstperson", s.hide_head_in_first_person);
  apply_float(table, "camera", "thirdpersondistance", s.third_person_distance);
  apply_float(table, "camera", "firstpersoneyeheight", s.first_person_eye_height);
  apply_float(table, "camera", "firstpersonnearclip", s.first_person_near_clip);
  apply_float(table, "camera", "firstpersoneyeoffset", s.first_person_eye_offset);

  apply_string(table, "movement", "forward", s.forward);
  apply_string(table, "movement", "backward", s.backward);
  apply_string(table, "movement", "left", s.left);
  apply_string(table, "movement", "right", s.right);
  apply_bool(table, "movement", "stoponrelease", s.stop_on_release);
  apply_bool(table, "movement", "camerarelative", s.camera_relative);

  apply_string(table, "combat", "attackbutton", s.attack_button);
  apply_string(table, "combat", "blockbutton", s.block_button);
  apply_bool(table, "combat", "blockwhileheld", s.block_while_held);
  apply_bool(table, "combat", "oneattackperpress", s.one_attack_per_press);
  apply_bool(table, "combat", "requirehostiletarget", s.require_hostile_target);
  apply_bool(table, "combat", "approachtargetifoutofrange", s.approach_if_out_of_range);

  apply_string(table, "hotkeys", "toggledirectcontrol", s.toggle_direct_control);
  apply_string(table, "hotkeys", "togglefirstperson", s.toggle_camera);
  apply_string(table, "hotkeys", "togglecamera", s.toggle_camera);
  apply_string(table, "hotkeys", "pingwheel", s.ping_wheel);
  apply_string(table, "hotkeys", "freecursor", s.free_cursor);

  apply_bool(table, "compatibility", "suspendinputfordialogue", s.suspend_dialogue);
  apply_bool(table, "compatibility", "suspendinputforinventory", s.suspend_inventory);
  apply_bool(table, "compatibility", "suspendinputfortrade", s.suspend_trade);
  apply_bool(table, "compatibility", "suspendinputformap", s.suspend_map);
  apply_bool(table, "compatibility", "resetheldbuttonsonload", s.reset_held_on_load);
  apply_bool(table, "compatibility", "controlselectedcharacteronly", s.control_selected_only);
  apply_bool(table, "compatibility", "keepsquadai", s.keep_squad_ai);

  return s;
}

}  // namespace kfpc
