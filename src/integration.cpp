#include "integration.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "camera.h"
#include "log.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <sstream>

namespace kfpc {
namespace {

struct Signature {
  const char* name;
  uint32_t rva;
  const uint8_t* bytes;
  size_t size;
};

constexpr uint8_t kHandGetCharacter[] = {
    0x48, 0x8B, 0xD1, 0x48, 0x8D, 0x0D, 0x76, 0x6B,
    0x99, 0x01, 0x41, 0xB0, 0x01, 0xE9, 0x75, 0x1A,
};
constexpr uint8_t kSetDirectMovement[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x30, 0x48, 0x8B, 0xDA, 0xBA, 0x02, 0x00,
};
constexpr uint8_t kSetMovementMode[] = {
    0x48, 0x83, 0xEC, 0x28, 0x89, 0x91, 0x78, 0x03,
    0x00, 0x00, 0x83, 0xFA, 0x01, 0x74, 0x1A, 0x33,
};
constexpr uint8_t kGetCharacterPosition[] = {
    0x40, 0x55, 0x57, 0x48, 0x83, 0xEC, 0x48, 0x83,
    0xB9, 0xF8, 0x02, 0x00, 0x00, 0x00, 0x48, 0x8B,
};
constexpr uint8_t kPlayerMoveOrderDefault[] = {
    0x48, 0x89, 0x6C, 0x24, 0x20, 0x56, 0x41, 0x54,
    0x41, 0x56, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8D,
};

constexpr Signature kFunctions[] = {
    {"Hand::getCharacter", 0x0079D410, kHandGetCharacter, sizeof(kHandGetCharacter)},
    {"CharMovement::setDirectMovement", 0x00333300, kSetDirectMovement,
     sizeof(kSetDirectMovement)},
    {"CharMovement::setMovementMode", 0x0065F110, kSetMovementMode,
     sizeof(kSetMovementMode)},
    {"Character::getPosition", 0x005CE680, kGetCharacterPosition,
     sizeof(kGetCharacterPosition)},
    {"Character::playerMoveOrderDefault", 0x005D22B0, kPlayerMoveOrderDefault,
     sizeof(kPlayerMoveOrderDefault)},
};

using GetRootFn = void*(__fastcall*)();
using AddFrameListenerFn = void(__fastcall*)(void*, void*);
using RemoveFrameListenerFn = void(__fastcall*)(void*, void*);
using FrameCallbackFn = bool(__fastcall*)(void*, const void*);
using HandGetCharacterFn = void*(__fastcall*)(void*);

struct ListenerObject {
  void** vtable = nullptr;
};

HMODULE g_ogre_module = nullptr;
void* g_ogre_root = nullptr;
RemoveFrameListenerFn g_remove_frame_listener = nullptr;
std::array<void*, 5> g_listener_vtable{};
ListenerObject g_listener{};
volatile LONG g_frame_logged = 0;
bool g_listener_installed = false;
ULONGLONG g_last_character_probe_ms = 0;
void* g_last_player_interface = nullptr;
void* g_last_character = nullptr;
void* g_last_character_via_ptr = nullptr;
LONG g_last_probe_state = -1;
uint64_t g_last_selection_count = UINT64_MAX;
uint64_t g_last_hand_qword0 = UINT64_MAX;
bool g_character_probe_faulted = false;

bool readable_range(const void* address, size_t size) {
  if (!address || size == 0) {
    return false;
  }
  MEMORY_BASIC_INFORMATION info{};
  if (VirtualQuery(address, &info, sizeof(info)) != sizeof(info) ||
      info.State != MEM_COMMIT || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0) {
    return false;
  }
  const DWORD protection = info.Protect & 0xFF;
  if (protection != PAGE_READONLY && protection != PAGE_READWRITE &&
      protection != PAGE_WRITECOPY && protection != PAGE_EXECUTE_READ &&
      protection != PAGE_EXECUTE_READWRITE && protection != PAGE_EXECUTE_WRITECOPY) {
    return false;
  }
  const uintptr_t begin = reinterpret_cast<uintptr_t>(address);
  const uintptr_t region = reinterpret_cast<uintptr_t>(info.BaseAddress);
  if (begin < region) {
    return false;
  }
  const uint64_t offset = begin - region;
  return offset <= info.RegionSize &&
         size <= info.RegionSize - static_cast<size_t>(offset);
}

bool guarded_read_pointer(const void* address, void** value) {
  if (!readable_range(address, sizeof(*value)) || !value) {
    return false;
  }
  __try {
    *value = *reinterpret_cast<void* const*>(address);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

bool guarded_read_u64(const void* address, uint64_t* value) {
  if (!readable_range(address, sizeof(*value)) || !value) {
    return false;
  }
  __try {
    *value = *reinterpret_cast<const uint64_t*>(address);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

void* __fastcall guarded_get_character(HandGetCharacterFn function, void* hand,
                                       bool* faulted) {
  __try {
    return function(hand);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    if (faulted) {
      *faulted = true;
    }
    return nullptr;
  }
}

void append_guarded_qwords(std::ostringstream& message, const char* label,
                           const void* object, size_t first_offset, size_t count) {
  message << ' ' << label << "={";
  for (size_t i = 0; i < count; ++i) {
    const size_t offset = first_offset + i * sizeof(uint64_t);
    uint64_t value = 0;
    if (i != 0) {
      message << ',';
    }
    message << "+0x" << std::hex << offset << ':';
    if (guarded_read_u64(
            reinterpret_cast<const void*>(reinterpret_cast<uintptr_t>(object) + offset),
            &value)) {
      message << "0x" << value;
    } else {
      message << "?";
    }
  }
  message << '}';
}

const char* rtti_type_name(void* object) {
  void* vtable = nullptr;
  if (!guarded_read_pointer(object, &vtable) || !vtable) {
    return "";
  }
  void* locator = nullptr;
  if (!guarded_read_pointer(reinterpret_cast<const void*>(
                                reinterpret_cast<uintptr_t>(vtable) - sizeof(void*)),
                            &locator) ||
      !locator) {
    return "";
  }
  uint32_t signature = 0;
  uint32_t type_rva = 0;
  if (!readable_range(locator, 20)) {
    return "";
  }
  __try {
    signature = *reinterpret_cast<const uint32_t*>(locator);
    type_rva = *reinterpret_cast<const uint32_t*>(
        reinterpret_cast<const uint8_t*>(locator) + 12);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return "";
  }
  if (signature != 1 || type_rva == 0) {
    return "";
  }
  // The type descriptor RVA is relative to the module that owns the vtable
  // (OGRE classes live in OgreMain_x64.dll, not in kenshi_x64.exe).
  HMODULE owner = nullptr;
  if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                              GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          reinterpret_cast<LPCWSTR>(vtable), &owner) ||
      !owner) {
    return "";
  }
  const auto* image = reinterpret_cast<const uint8_t*>(owner);
  const char* name = reinterpret_cast<const char*>(image + type_rva + 16);
  if (!readable_range(name, 8)) {
    return "";
  }
  return name;
}

void probe_selected_character() {
  if (g_character_probe_faulted) {
    return;
  }

  const auto* image = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
  if (!image) {
    return;
  }

  void* player_interface = nullptr;
  void* character = nullptr;
  void* character_via_ptr = nullptr;
  uint64_t selection_count = 0;
  uint64_t hand_qword0 = 0;
  LONG state = 0;
  bool selection_count_readable = false;
  const auto* player_interface_slot = reinterpret_cast<const void*>(
      reinterpret_cast<uintptr_t>(image + 0x02134110) + 0x580);
  if (!guarded_read_pointer(player_interface_slot, &player_interface)) {
    state = 1;
  } else if (!player_interface) {
    state = 2;
  } else {
    selection_count_readable = guarded_read_u64(
        reinterpret_cast<const void*>(
            reinterpret_cast<uintptr_t>(player_interface) + 0x228),
        &selection_count);
    void* embedded_hand = reinterpret_cast<void*>(
        reinterpret_cast<uintptr_t>(player_interface) + 0xF0);
    void* hand_as_pointer = nullptr;
    guarded_read_u64(embedded_hand, &hand_qword0);
    guarded_read_pointer(embedded_hand, &hand_as_pointer);

    if (!readable_range(embedded_hand, sizeof(void*))) {
      state = 4;
    } else {
      bool faulted = false;
      const auto get_character = reinterpret_cast<HandGetCharacterFn>(
          const_cast<uint8_t*>(image) + 0x0079D410);
      // Kenshi `hand` is an embedded value. `this` is PlayerInterface+0xF0.
      character = guarded_get_character(get_character, embedded_hand, &faulted);
      if (!faulted && hand_as_pointer && hand_as_pointer != embedded_hand) {
        character_via_ptr =
            guarded_get_character(get_character, hand_as_pointer, &faulted);
      }
      if (faulted) {
        g_character_probe_faulted = true;
        state = 6;
      } else if (!character) {
        state = 7;
      } else {
        state = 8;
      }
    }
    if (!selection_count_readable && state != 6) {
      state = 3;
    }
  }

  if (state != g_last_probe_state || player_interface != g_last_player_interface ||
      character != g_last_character || character_via_ptr != g_last_character_via_ptr ||
      selection_count != g_last_selection_count ||
      hand_qword0 != g_last_hand_qword0) {
    std::ostringstream message;
    message << std::hex;
    message << "selected-character probe: state=" << std::dec << state
            << " selection_count_0x228=";
    if (selection_count_readable) {
      message << "0x" << std::hex << selection_count;
    } else {
      message << "unreadable";
    }
    message << " player=0x" << std::hex
            << reinterpret_cast<uintptr_t>(player_interface) << " embedded_hand=0x"
            << (player_interface ? reinterpret_cast<uintptr_t>(player_interface) + 0xF0
                                 : 0)
            << " hand_qword0=0x" << hand_qword0 << " character=0x"
            << reinterpret_cast<uintptr_t>(character) << " character_via_ptr=0x"
            << reinterpret_cast<uintptr_t>(character_via_ptr);
    if (character) {
      const char* type_name = rtti_type_name(character);
      if (type_name && type_name[0]) {
        message << " rtti=" << type_name;
      }
    }
    if (player_interface) {
      append_guarded_qwords(message, "hand_value", player_interface, 0xF0, 6);
    }
    if (state == 6) {
      log_error(message.str() + "; probe disabled after guarded access fault");
    } else {
      log_info(message.str());
    }
    g_last_probe_state = state;
    g_last_player_interface = player_interface;
    g_last_character = character;
    g_last_character_via_ptr = character_via_ptr;
    g_last_selection_count = selection_count;
    g_last_hand_qword0 = hand_qword0;
  }
}

struct Vec3 {
  float x, y, z;
};
using CharacterGetPositionFn = Vec3*(__fastcall*)(void*, Vec3*);

bool guarded_read_f32(const void* address, float* value) {
  if (!value || !readable_range(address, sizeof(float))) {
    return false;
  }
  __try {
    *value = *reinterpret_cast<const float*>(address);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

bool guarded_get_position(CharacterGetPositionFn function, void* character, Vec3* out) {
  __try {
    function(character, out);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

void* field_pointer(void* base, size_t offset) {
  void* value = nullptr;
  if (!base) {
    return nullptr;
  }
  guarded_read_pointer(
      reinterpret_cast<const void*>(reinterpret_cast<uintptr_t>(base) + offset), &value);
  return value;
}

void append_pointer_with_type(std::ostringstream& message, const char* label, void* pointer) {
  message << ' ' << label << "=0x" << std::hex << reinterpret_cast<uintptr_t>(pointer);
  if (pointer) {
    const char* type_name = rtti_type_name(pointer);
    if (type_name && type_name[0]) {
      message << '(' << type_name << ')';
    }
  }
}

// 0.3.1: read-only check of KenshiLib-derived layouts on 1.0.68.
// Character::getPosition, Character+0x640/+0x648, PlayerInterface+0x30 -> CameraClass
// (+0x18 yaw, +0x1C pitch, +0x58 center node, +0x68 Ogre::Camera*, +0x70 node, +0xBF free cam).
ULONGLONG g_last_layout_probe_ms = 0;
int g_layout_probe_lines = 0;
bool g_position_faulted = false;

void probe_layouts(void* player_interface, void* character) {
  if (!character || g_layout_probe_lines >= 60) {
    return;
  }
  const ULONGLONG now = GetTickCount64();
  if (now - g_last_layout_probe_ms < 3000) {
    return;
  }
  g_last_layout_probe_ms = now;
  ++g_layout_probe_lines;

  const auto* image = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
  std::ostringstream message;
  message << "layout probe:";
  if (!g_position_faulted) {
    Vec3 pos{};
    const auto get_position = reinterpret_cast<CharacterGetPositionFn>(
        const_cast<uint8_t*>(image) + 0x005CE680);
    if (guarded_get_position(get_position, character, &pos)) {
      message << " position=(" << pos.x << ',' << pos.y << ',' << pos.z << ')';
    } else {
      g_position_faulted = true;
      message << " position=FAULT(disabled)";
    }
  }
  append_pointer_with_type(message, "movement_0x640", field_pointer(character, 0x640));
  append_pointer_with_type(message, "body_0x648", field_pointer(character, 0x648));

  void* camera_class = field_pointer(player_interface, 0x30);
  append_pointer_with_type(message, "camera_class_0x30", camera_class);
  if (camera_class) {
    float yaw = 0.0f;
    float pitch = 0.0f;
    const auto base = reinterpret_cast<uintptr_t>(camera_class);
    if (guarded_read_f32(reinterpret_cast<const void*>(base + 0x18), &yaw) &&
        guarded_read_f32(reinterpret_cast<const void*>(base + 0x1C), &pitch)) {
      message << " yaw=" << yaw << " pitch=" << pitch;
    }
    append_pointer_with_type(message, "center_0x58", field_pointer(camera_class, 0x58));
    append_pointer_with_type(message, "ogre_camera_0x68", field_pointer(camera_class, 0x68));
    append_pointer_with_type(message, "node_0x70", field_pointer(camera_class, 0x70));
    append_guarded_qwords(message, "camera_window", camera_class, 0, 25);
    uint64_t flags = 0;
    if (guarded_read_u64(reinterpret_cast<const void*>(base + 0xB8), &flags)) {
      message << " free_camera_0xBF=" << std::dec << ((flags >> 56) & 0xFF);
    }
  }
  log_info(message.str());
}

bool __fastcall observed_frame_started(void*, const void*) {
  if (InterlockedExchange(&g_frame_logged, 1) == 0) {
    log_info("OGRE frame observer: first frame callback received");
  }
  const ULONGLONG now = GetTickCount64();
  if (now - g_last_character_probe_ms >= 1000) {
    g_last_character_probe_ms = now;
    probe_selected_character();
    probe_layouts(g_last_player_interface, g_last_character);
  }
  camera_frame(g_last_player_interface, g_last_character, "started");
  return true;
}

// Slot 2 in Lo-Fi's FrameListener: fires after this frame's skeleton animation update.
void __fastcall observed_post_animation(void*) {
  camera_frame(g_last_player_interface, g_last_character, "post_anim");
}

const IMAGE_SECTION_HEADER* find_section(const IMAGE_NT_HEADERS64* nt,
                                         const char* expected_name) {
  const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
  for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
    char name[IMAGE_SIZEOF_SHORT_NAME + 1]{};
    std::memcpy(name, section->Name, IMAGE_SIZEOF_SHORT_NAME);
    if (std::strcmp(name, expected_name) == 0) {
      return section;
    }
  }
  return nullptr;
}

bool rva_in_section(const IMAGE_NT_HEADERS64* nt,
                    const IMAGE_SECTION_HEADER* section,
                    uint32_t rva,
                    size_t width) {
  if (!section || rva < section->VirtualAddress) {
    return false;
  }
  const uint64_t section_end = static_cast<uint64_t>(section->VirtualAddress) +
                               std::max(section->Misc.VirtualSize,
                                        section->SizeOfRawData);
  const uint64_t range_end = static_cast<uint64_t>(rva) + width;
  return range_end <= section_end && range_end <= nt->OptionalHeader.SizeOfImage;
}

size_t count_matches(const uint8_t* text, size_t text_size,
                     const uint8_t* pattern, size_t pattern_size) {
  if (!text || !pattern || pattern_size == 0 || pattern_size > text_size) {
    return 0;
  }
  size_t count = 0;
  const size_t last = text_size - pattern_size;
  for (size_t offset = 0; offset <= last; ++offset) {
    if (std::memcmp(text + offset, pattern, pattern_size) == 0) {
      ++count;
      if (count > 1) {
        return count;
      }
    }
  }
  return count;
}

}  // namespace

bool start_ogre_frame_observer() {
  if (g_listener_installed) {
    return true;
  }

  g_ogre_module = GetModuleHandleW(L"OgreMain_x64.dll");
  if (!g_ogre_module) {
    log_error("OGRE observer: OgreMain_x64.dll is not loaded");
    return false;
  }

  constexpr char kGetRootName[] =
      "?getSingletonPtr@?$Singleton@VRoot@Ogre@@@Ogre@@SAPEAVRoot@2@XZ";
  constexpr char kAddListenerName[] =
      "?addFrameListener@Root@Ogre@@QEAAXPEAVFrameListener@2@@Z";
  constexpr char kRemoveListenerName[] =
      "?removeFrameListener@Root@Ogre@@QEAAXPEAVFrameListener@2@@Z";
  constexpr char kFrameListenerVtableName[] = "??_7FrameListener@Ogre@@6B@";
  constexpr char kFrameStartedName[] =
      "?frameStarted@FrameListener@Ogre@@UEAA_NAEBUFrameEvent@2@@Z";
  constexpr char kFrameQueuedName[] =
      "?frameRenderingQueued@FrameListener@Ogre@@UEAA_NAEBUFrameEvent@2@@Z";
  constexpr char kPostAnimationName[] =
      "?framePostAnimationUpdates@FrameListener@Ogre@@UEAAXXZ";
  constexpr char kFrameEndedName[] =
      "?frameEnded@FrameListener@Ogre@@UEAA_NAEBUFrameEvent@2@@Z";

  const auto get_root = reinterpret_cast<GetRootFn>(
      GetProcAddress(g_ogre_module, kGetRootName));
  const auto add_listener = reinterpret_cast<AddFrameListenerFn>(
      GetProcAddress(g_ogre_module, kAddListenerName));
  g_remove_frame_listener = reinterpret_cast<RemoveFrameListenerFn>(
      GetProcAddress(g_ogre_module, kRemoveListenerName));
  auto* base_vtable = reinterpret_cast<void**>(
      GetProcAddress(g_ogre_module, kFrameListenerVtableName));
  const auto base_frame_started = GetProcAddress(g_ogre_module, kFrameStartedName);
  const auto base_frame_queued = GetProcAddress(g_ogre_module, kFrameQueuedName);
  const auto base_post_animation = GetProcAddress(g_ogre_module, kPostAnimationName);
  const auto base_frame_ended = GetProcAddress(g_ogre_module, kFrameEndedName);

  if (!get_root || !add_listener || !g_remove_frame_listener || !base_vtable ||
      !base_frame_started || !base_frame_queued || !base_post_animation ||
      !base_frame_ended || base_vtable[0] != base_frame_started ||
      base_vtable[1] != base_frame_queued ||
      base_vtable[2] != base_post_animation ||
      base_vtable[3] != base_frame_ended) {
    log_error("OGRE observer: required exports or FrameListener ABI check failed");
    return false;
  }

  g_ogre_root = get_root();
  if (!g_ogre_root) {
    log_error("OGRE observer: Root singleton is unavailable");
    return false;
  }

  std::copy_n(base_vtable, g_listener_vtable.size(), g_listener_vtable.begin());
  g_listener_vtable[0] = reinterpret_cast<void*>(
      static_cast<FrameCallbackFn>(&observed_frame_started));
  g_listener_vtable[2] = reinterpret_cast<void*>(&observed_post_animation);
  camera_init(g_ogre_module);
  g_listener.vtable = g_listener_vtable.data();

  add_listener(g_ogre_root, &g_listener);
  g_listener_installed = true;
  HMODULE self = nullptr;
  GetModuleHandleExW(
      GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
      reinterpret_cast<LPCWSTR>(&start_ogre_frame_observer), &self);
  log_info("OGRE observer: frame listener installed; no gameplay state is changed");
  return true;
}

void stop_ogre_frame_observer() {
  if (!g_listener_installed) {
    return;
  }
  camera_shutdown();
  if (g_ogre_root && g_remove_frame_listener) {
    g_remove_frame_listener(g_ogre_root, &g_listener);
    log_info("OGRE observer: frame listener removed");
  } else {
    log_error("OGRE observer: cannot safely remove registered frame listener");
  }
  g_listener_installed = false;
  g_ogre_root = nullptr;
  g_remove_frame_listener = nullptr;
  g_ogre_module = nullptr;
  g_listener.vtable = nullptr;
  g_listener_vtable.fill(nullptr);
  InterlockedExchange(&g_frame_logged, 0);
  g_last_character_probe_ms = 0;
  g_last_player_interface = nullptr;
  g_last_character = nullptr;
  g_last_character_via_ptr = nullptr;
  g_last_probe_state = -1;
  g_last_selection_count = UINT64_MAX;
  g_last_hand_qword0 = UINT64_MAX;
  g_character_probe_faulted = false;
}

bool validate_1_0_68_integration_profile() {
  const auto* base = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
  if (!base) {
    log_error("1.0.68 profile: main module handle unavailable");
    return false;
  }

  const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
  if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 ||
      dos->e_lfanew > 0x100000) {
    log_error("1.0.68 profile: invalid DOS header");
    return false;
  }

  const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
  if (nt->Signature != IMAGE_NT_SIGNATURE ||
      nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
      nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
    log_error("1.0.68 profile: invalid x64 PE header");
    return false;
  }

  const auto* text = find_section(nt, ".text");
  const auto* data = find_section(nt, ".data");
  if (!text || (text->Characteristics & IMAGE_SCN_MEM_EXECUTE) == 0 ||
      !data || (data->Characteristics & IMAGE_SCN_MEM_WRITE) == 0 ||
      !rva_in_section(nt, data, 0x02134110, sizeof(void*))) {
    log_error("1.0.68 profile: expected executable .text / writable GameWorld .data layout not found");
    return false;
  }
  log_info("1.0.68 profile: GameWorld RVA 0x2134110 is within writable .data");

  if (text->Misc.VirtualSize == 0 ||
      !rva_in_section(nt, text, text->VirtualAddress, text->Misc.VirtualSize)) {
    log_error("1.0.68 profile: invalid .text bounds");
    return false;
  }

  const uint8_t* text_base = base + text->VirtualAddress;
  const size_t text_size = text->Misc.VirtualSize;
  for (const auto& signature : kFunctions) {
    if (!rva_in_section(nt, text, signature.rva, signature.size) ||
        std::memcmp(base + signature.rva, signature.bytes, signature.size) != 0) {
      log_error(std::string("1.0.68 profile: signature mismatch for ") + signature.name);
      return false;
    }
    const size_t matches = count_matches(text_base, text_size, signature.bytes,
                                         signature.size);
    if (matches != 1) {
      log_error(std::string("1.0.68 profile: signature is not unique for ") +
                signature.name);
      return false;
    }
    std::ostringstream message;
    message << "1.0.68 profile: " << signature.name << " RVA=0x" << std::hex
            << std::uppercase << signature.rva << " matched once";
    log_info(message.str());
  }

  return true;
}

}  // namespace kfpc
