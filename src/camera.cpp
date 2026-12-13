#include "camera.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "config.h"
#include "kfpc.h"
#include "log.h"

#include <cctype>
#include <cmath>
#include <cstdint>
#include <sstream>
#include <string>

namespace kfpc {
namespace {

struct Vec3 {
  float x, y, z;
};
struct Quat {
  float w, x, y, z;  // Ogre::Quaternion layout
};

// MSVC x64: members returning Vector3/Quaternion by value take a hidden result pointer after `this`.
using NodeVec3Fn = Vec3*(__fastcall*)(void* node, Vec3* out);
using NodeQuatFn = Quat*(__fastcall*)(void* node, Quat* out);
using GetParentNodeFn = void*(__fastcall*)(const void* movable);
using CameraGetVec3RefFn = const Vec3*(__fastcall*)(const void* camera);
using CameraSetVec3Fn = void(__fastcall*)(void* camera, const Vec3* value);
using GetNearClipFn = float(__fastcall*)(const void* frustum);
using SetNearClipFn = void(__fastcall*)(void* frustum, float value);

struct OgreApi {
  NodeVec3Fn derived_position = nullptr;     // Node::_getDerivedPositionUpdated
  NodeQuatFn derived_orientation = nullptr;  // Node::_getDerivedOrientationUpdated
  NodeVec3Fn derived_scale = nullptr;        // Node::_getDerivedScaleUpdated
  GetParentNodeFn get_parent_node = nullptr; // MovableObject::getParentNode
  CameraGetVec3RefFn camera_get_position = nullptr;
  CameraSetVec3Fn camera_set_position = nullptr;
  GetNearClipFn get_near_clip = nullptr;
  SetNearClipFn set_near_clip = nullptr;
  const void* entity_vtable = nullptr;  // ??_7Entity@Ogre@@6BMovableObject@1@@
  const void* camera_vtable = nullptr;  // ??_7Camera@Ogre@@6BMovableObject@1@@
};

OgreApi g_api;
bool g_ready = false;
bool g_faulted = false;

bool g_first_person = false;
void* g_camera = nullptr;
Vec3 g_saved_local_position{};
float g_saved_near_clip = 0.0f;
float g_eye_height = 17.0f;
float g_near_clip = 1.0f;
int g_toggle_vk = VK_F6;
bool g_toggle_was_down = false;
int g_debug_lines = 0;

// Kenshi 1.0.68 layout (KenshiLib names, verified live in 0.3.x / field note):
// PlayerInterface+0x30 -> CameraClass; CameraClass+0x68 -> Ogre::Camera*.
// Character+0x448 -> AnimationClass; AnimationClass+0xA8 -> body Ogre::Entity*.
constexpr size_t kPlayerCameraClass = 0x30;
constexpr size_t kCameraClassOgreCamera = 0x68;
constexpr size_t kCharacterAnimation = 0x448;
constexpr size_t kAnimationBodyEntity = 0xA8;

bool readable(const void* address, size_t size) {
  if (!address) {
    return false;
  }
  MEMORY_BASIC_INFORMATION info{};
  if (VirtualQuery(address, &info, sizeof(info)) != sizeof(info) || info.State != MEM_COMMIT ||
      (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0) {
    return false;
  }
  const uintptr_t begin = reinterpret_cast<uintptr_t>(address);
  const uintptr_t region = reinterpret_cast<uintptr_t>(info.BaseAddress);
  return begin >= region && begin - region + size <= info.RegionSize;
}

void* read_pointer(const void* base, size_t offset) {
  if (!base) {
    return nullptr;
  }
  const auto* slot = reinterpret_cast<const uint8_t*>(base) + offset;
  if (!readable(slot, sizeof(void*))) {
    return nullptr;
  }
  __try {
    return *reinterpret_cast<void* const*>(slot);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return nullptr;
  }
}

bool has_vtable(const void* object, const void* vtable) {
  return object && vtable && read_pointer(object, 0) == vtable;
}

int parse_key(const std::string& name, int fallback) {
  std::string n;
  for (char c : name) {
    if (!std::isspace(static_cast<unsigned char>(c))) {
      n.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
    }
  }
  if (n.size() >= 2 && n[0] == 'F' && std::isdigit(static_cast<unsigned char>(n[1]))) {
    const int index = std::atoi(n.c_str() + 1);
    if (index >= 1 && index <= 12) {
      return VK_F1 + index - 1;
    }
  }
  if (n.size() == 1 && std::isalnum(static_cast<unsigned char>(n[0]))) {
    return n[0];
  }
  if (n == "ALT") return VK_MENU;
  if (n == "TAB") return VK_TAB;
  if (n == "HOME") return VK_HOME;
  if (n == "END") return VK_END;
  if (n == "INSERT") return VK_INSERT;
  return fallback;
}

bool game_has_focus() {
  const HWND foreground = GetForegroundWindow();
  DWORD pid = 0;
  GetWindowThreadProcessId(foreground, &pid);
  return foreground && pid == GetCurrentProcessId();
}

void reload_settings() {
  const Settings s = load_settings(game_directory());
  g_eye_height = s.first_person_eye_height;
  g_near_clip = s.first_person_near_clip;
  g_toggle_vk = parse_key(s.toggle_camera, VK_F6);
}

Vec3 rotate(const Quat& q, const Vec3& v) {
  // v' = q * v * q^-1 for a unit quaternion.
  const Vec3 u{q.x, q.y, q.z};
  const float s = q.w;
  const float uv = u.x * v.x + u.y * v.y + u.z * v.z;
  const float uu = u.x * u.x + u.y * u.y + u.z * u.z;
  const Vec3 cross{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
  return {2.0f * uv * u.x + (s * s - uu) * v.x + 2.0f * s * cross.x,
          2.0f * uv * u.y + (s * s - uu) * v.y + 2.0f * s * cross.y,
          2.0f * uv * u.z + (s * s - uu) * v.z + 2.0f * s * cross.z};
}

Quat conjugate(const Quat& q) { return {q.w, -q.x, -q.y, -q.z}; }

bool finite(const Vec3& v) {
  return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

// All OGRE calls below run inside SEH; any fault disables the camera feature until restart.
bool guarded_eye_position(void* entity, Vec3* eye) {
  __try {
    void* body_node = g_api.get_parent_node(entity);
    if (!body_node) {
      return false;
    }
    Vec3 base{};
    g_api.derived_position(body_node, &base);
    *eye = {base.x, base.y + g_eye_height, base.z};
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    g_faulted = true;
    return false;
  }
}

bool guarded_place_camera(void* camera, const Vec3& eye, Vec3* local_out) {
  __try {
    void* parent = g_api.get_parent_node(camera);
    if (!parent) {
      return false;
    }
    Vec3 parent_position{};
    Quat parent_orientation{};
    Vec3 parent_scale{};
    g_api.derived_position(parent, &parent_position);
    g_api.derived_orientation(parent, &parent_orientation);
    g_api.derived_scale(parent, &parent_scale);
    const Vec3 delta{eye.x - parent_position.x, eye.y - parent_position.y,
                     eye.z - parent_position.z};
    Vec3 local = rotate(conjugate(parent_orientation), delta);
    if (std::fabs(parent_scale.x) > 1e-4f) local.x /= parent_scale.x;
    if (std::fabs(parent_scale.y) > 1e-4f) local.y /= parent_scale.y;
    if (std::fabs(parent_scale.z) > 1e-4f) local.z /= parent_scale.z;
    if (!finite(local)) {
      return false;
    }
    g_api.camera_set_position(camera, &local);
    *local_out = local;
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    g_faulted = true;
    return false;
  }
}

bool guarded_save_camera(void* camera) {
  __try {
    g_saved_local_position = *g_api.camera_get_position(camera);
    g_saved_near_clip = g_api.get_near_clip(camera);
    g_api.set_near_clip(camera, g_near_clip);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    g_faulted = true;
    return false;
  }
}

void guarded_restore_camera(void* camera) {
  __try {
    g_api.camera_set_position(camera, &g_saved_local_position);
    if (g_saved_near_clip > 0.0f) {
      g_api.set_near_clip(camera, g_saved_near_clip);
    }
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    g_faulted = true;
  }
}

void* find_ogre_camera(void* player_interface) {
  void* camera_class = read_pointer(player_interface, kPlayerCameraClass);
  void* camera = read_pointer(camera_class, kCameraClassOgreCamera);
  return has_vtable(camera, g_api.camera_vtable) ? camera : nullptr;
}

void* find_body_entity(void* character) {
  void* animation = read_pointer(character, kCharacterAnimation);
  void* entity = read_pointer(animation, kAnimationBodyEntity);
  return has_vtable(entity, g_api.entity_vtable) ? entity : nullptr;
}

void leave_first_person(const char* reason) {
  if (!g_first_person) {
    return;
  }
  if (g_camera && !g_faulted) {
    guarded_restore_camera(g_camera);
  }
  g_first_person = false;
  g_camera = nullptr;
  log_info(std::string("camera: first person off (") + reason + ")");
}

void enter_first_person(void* player_interface, void* character) {
  reload_settings();
  void* camera = find_ogre_camera(player_interface);
  void* entity = find_body_entity(character);
  if (!camera || !entity) {
    std::ostringstream m;
    m << "camera: first person refused, camera=0x" << std::hex
      << reinterpret_cast<uintptr_t>(camera) << " body_entity=0x"
      << reinterpret_cast<uintptr_t>(entity);
    log_warn(m.str());
    return;
  }
  if (!guarded_save_camera(camera)) {
    log_error("camera: fault while saving camera state; camera feature disabled");
    return;
  }
  g_camera = camera;
  g_first_person = true;
  g_debug_lines = 0;
  std::ostringstream m;
  m << "camera: first person on, eye_height=" << g_eye_height << " near_clip=" << g_near_clip
    << " saved_local=(" << g_saved_local_position.x << ',' << g_saved_local_position.y << ','
    << g_saved_local_position.z << ") saved_near=" << g_saved_near_clip;
  log_info(m.str());
}

}  // namespace

bool camera_init(void* ogre_module) {
  const auto module = static_cast<HMODULE>(ogre_module);
  if (!module) {
    return false;
  }
  auto proc = [module](const char* name) { return GetProcAddress(module, name); };
  g_api.derived_position = reinterpret_cast<NodeVec3Fn>(
      proc("?_getDerivedPositionUpdated@Node@Ogre@@QEAA?AVVector3@2@XZ"));
  g_api.derived_orientation = reinterpret_cast<NodeQuatFn>(
      proc("?_getDerivedOrientationUpdated@Node@Ogre@@QEAA?AVQuaternion@2@XZ"));
  g_api.derived_scale = reinterpret_cast<NodeVec3Fn>(
      proc("?_getDerivedScaleUpdated@Node@Ogre@@QEAA?AVVector3@2@XZ"));
  g_api.get_parent_node = reinterpret_cast<GetParentNodeFn>(
      proc("?getParentNode@MovableObject@Ogre@@QEBAPEAVNode@2@XZ"));
  g_api.camera_get_position = reinterpret_cast<CameraGetVec3RefFn>(
      proc("?getPosition@Camera@Ogre@@QEBAAEBVVector3@2@XZ"));
  g_api.camera_set_position = reinterpret_cast<CameraSetVec3Fn>(
      proc("?setPosition@Camera@Ogre@@QEAAXAEBVVector3@2@@Z"));
  g_api.get_near_clip = reinterpret_cast<GetNearClipFn>(
      proc("?getNearClipDistance@Camera@Ogre@@UEBAMXZ"));
  g_api.set_near_clip = reinterpret_cast<SetNearClipFn>(
      proc("?setNearClipDistance@Frustum@Ogre@@UEAAXM@Z"));
  g_api.entity_vtable = reinterpret_cast<const void*>(
      proc("??_7Entity@Ogre@@6BMovableObject@1@@"));
  g_api.camera_vtable = reinterpret_cast<const void*>(
      proc("??_7Camera@Ogre@@6BMovableObject@1@@"));

  g_ready = g_api.derived_position && g_api.derived_orientation && g_api.derived_scale &&
            g_api.get_parent_node && g_api.camera_get_position && g_api.camera_set_position &&
            g_api.get_near_clip && g_api.set_near_clip && g_api.entity_vtable &&
            g_api.camera_vtable;
  if (!g_ready) {
    log_error("camera: required OgreMain exports are missing; first person disabled");
    return false;
  }
  reload_settings();
  std::ostringstream m;
  m << "camera: OGRE exports resolved; toggle key vk=0x" << std::hex << g_toggle_vk;
  log_info(m.str());
  return true;
}

void camera_frame(void* player_interface, void* character) {
  if (!g_ready) {
    return;
  }
  if (g_faulted) {
    if (g_first_person) {
      g_first_person = false;
      g_camera = nullptr;
      log_error("camera: guarded fault; first person disabled until restart");
    }
    return;
  }

  const bool down = game_has_focus() && (GetAsyncKeyState(g_toggle_vk) & 0x8000) != 0;
  const bool pressed = down && !g_toggle_was_down;
  g_toggle_was_down = down;

  if (pressed) {
    if (g_first_person) {
      leave_first_person("toggle");
    } else if (player_interface && character) {
      enter_first_person(player_interface, character);
    } else {
      log_warn("camera: toggle ignored, no selected character");
    }
  }
  if (!g_first_person) {
    return;
  }

  void* camera = find_ogre_camera(player_interface);
  void* entity = character ? find_body_entity(character) : nullptr;
  if (!camera || camera != g_camera) {
    g_first_person = false;  // camera object replaced (load); nothing to restore on the new one
    g_camera = nullptr;
    log_info("camera: first person off (camera object changed)");
    return;
  }
  if (!entity) {
    leave_first_person("no selected character body");
    return;
  }
  Vec3 eye{};
  Vec3 local{};
  if (!guarded_eye_position(entity, &eye) || !guarded_place_camera(camera, eye, &local)) {
    if (g_faulted) {
      log_error("camera: guarded fault while placing camera");
    }
    return;
  }
  if (g_debug_lines < 5) {
    ++g_debug_lines;
    std::ostringstream m;
    m << "camera: eye=(" << eye.x << ',' << eye.y << ',' << eye.z << ") local=(" << local.x << ','
      << local.y << ',' << local.z << ')';
    log_info(m.str());
  }
}

void camera_shutdown() {
  leave_first_person("shutdown");
  g_ready = false;
}

}  // namespace kfpc
