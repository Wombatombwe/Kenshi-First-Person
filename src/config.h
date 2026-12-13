#pragma once

#include <string>

namespace kfpc {

struct Settings {
  bool enabled = true;
  bool first_person_enabled = true;
  bool third_person_enabled = true;
  bool direct_control_enabled = true;

  float fov = 90.0f;
  float mouse_sensitivity = 1.0f;
  bool invert_y = false;
  bool hide_head_in_first_person = true;
  float third_person_distance = 3.5f;
  float first_person_eye_height = 17.0f;  // Kenshi units (~10.8 per metre) above the body node
  float first_person_near_clip = 1.0f;
  float first_person_eye_offset = 1.5f;  // above the "Bip01 Head" bone, Kenshi units

  std::string forward = "W";
  std::string backward = "S";
  std::string left = "A";
  std::string right = "D";
  bool stop_on_release = true;
  bool camera_relative = true;

  std::string attack_button = "MouseLeft";
  std::string block_button = "MouseRight";
  bool block_while_held = true;
  bool one_attack_per_press = true;
  bool require_hostile_target = true;
  bool approach_if_out_of_range = true;

  std::string toggle_direct_control = "F1";
  std::string toggle_camera = "F6";  // F2 is game speed 1 in Kenshi
  std::string ping_wheel = "Q";
  std::string free_cursor = "ALT";

  bool suspend_dialogue = true;
  bool suspend_inventory = true;
  bool suspend_trade = true;
  bool suspend_map = true;
  bool reset_held_on_load = true;
  bool control_selected_only = true;
  bool keep_squad_ai = true;

  std::wstring loaded_from;
  bool file_found = false;
};

Settings load_settings(const std::wstring& game_dir);

}  // namespace kfpc
