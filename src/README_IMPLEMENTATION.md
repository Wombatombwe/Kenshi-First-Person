# KFPC implementation

KFPC is a standalone OGRE plugin loaded through `Plugins_x64.cfg`.

## Current workspace build

Version `0.3.0-stage2-embedded-hand` keeps the verified OGRE frame listener and replaces the selected-character probe:

- `PlayerInterface+0xF0` is treated as an embedded Kenshi `hand` value. `Hand::getCharacter` is called with `this = PlayerInterface+0xF0`.
- The previous probe dereferenced `+0xF0` as a pointer and called the getter on that target; live 0.2.x traces always saw a module address and a null `Character*`. That path is still logged as `character_via_ptr` for comparison.
- Dumps are capped (six qwords of the embedded hand). 0.2.9's wide candidate windows are not used; that build APPCRASHed in `MSVCR100.dll` before `dllStartPlugin`.
- The getter remains SEH-guarded. A successful pointer is named with MSVC RTTI when readable. No movement, camera, combat, or save writes.

## Build and install

Run `build.bat` from this directory. Output: `build/KFPC_x64.dll`. Link with `/MT` so the plugin does not depend on `vcruntime140.dll`.

Preserve `Plugins_x64.cfg` as ASCII/CRLF. A UTF-8 rewrite of that file previously crashed Kenshi in `MSVCR100.dll` before KFPC started.

No camera, movement, combat, or squad behavior is implemented yet. This remains a diagnostic build and is not playable.
