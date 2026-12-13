---
name: kenshi-kfpc
description: >-
  Guides KFPC (Kenshi First Person Combat): native OGRE plugin for first/third
  person camera, WASD, mouse combat, companions, ping wheel. Use when working
  on Kenshi, KFPC, RE_Kenshi, KenshiLib, FCS, Plugins_x64.cfg, camera, squad
  commands, or files under C:\Cursor Kenshi or the Kenshi Steam install.
---

# KFPC — Kenshi First Person Combat

## Paths

| Role | Path | Rule |
|---|---|---|
| Workspace | `C:\Cursor Kenshi\Kenshi-First-Person` (git repo) | Create and edit here only |
| Game root | `C:\Gamesteam\steamapps\common\Kenshi` | Read-only. Install only when the user asks |
| Spec | `docs/SPEC_RU.md` | Product requirements (camera, combat, companions, pings) |
| Sources | `src/`, `config/`, `docs/` | Plugin code and docs |

Do not copy the game into the workspace. Do not edit `kenshi_x64.exe` or vanilla `data/`. Deploy only generated plugin files (`*.dll`, `Plugins_x64.cfg` line, config folder) when the user asks to install.

## Game snapshot (Stage 0)

- Steam appid `233860`, buildid `13871665` = **Kenshi 1.0.68**
- Process: `kenshi_x64.exe` (~36.7 MB), x64
- Stack: OGRE 1.x (`OgreMain_x64.dll`), D3D11, PhysX, MyGUI, OIS, Steamworks
- Plugin load: `Plugins_x64.cfg` (`PluginFolder=.\`)
- Data mods: `mods/<name>/<name>.mod` + FCS (`forgotten construction set.exe`)
- Vanilla 1.0.68 free camera: `;` — do not fight it; KFPC follow/FP cameras are separate
- Current install has **no** RE_Kenshi / KenshiFP / extra OGRE plugins

Unknown exe version → log and **disable hooks**. Never ship guessed RVAs.

## Architecture choice

Prefer **standalone OGRE plugin** for Steam 1.0.68 (`Plugin=KFPC_x64` in `Plugins_x64.cfg`), with **build detection** so 1.0.65 (RE_Kenshi downgrade) can be supported later.

Use **RE_Kenshi + KenshiLib** only after the user accepts **GPLv3** (KenshiLib plugins generally must be GPLv3) and VS2010 x64 toolchain. Then: KenshiLib hook API, not a third-party detour library; no MyGUI from non-UI threads.

Review license **before** copying any file from RE_Kenshi, KenshiLib, KenshiFP, or other mods. KenshiFP (Nexus) is a **reference for behavior**, not a source dump.

## Hard constraints

- Use native locomotion, combat, and AI. No teleport, no HP/stat cheats, no save format changes on the first prototype.
- Manual input applies only to the **selected** character; squad keeps vanilla AI (`KeepSquadAI=1`).
- LMB: one attack per press, not per frame. RMB: hold-to-block, release to stop.
- Suspend combat mouse when dialogue / inventory / trade / map / menus are open.
- Do not invent function signatures or addresses. Integrate only from a reviewed open base or measured 1.0.68 signatures stored in workspace.

## Implementation order

0. Version gate + log + load `KFPC.ini`
1. Plugin lifecycle (load/unload, no game mutation)
2. First person, then third person, then F2 toggle
3. WASD + mouse look
4. Manual attack/block + targeting cone
5. Ping wheel (hold Q) → squad AI orders
6. Companion follow/hold/combat orders
7. Dialogue or fallback interaction UI
8. In-game test matrix (`docs/TECHNICAL_PLAN_RU.md` этап 7)

Modules from `План.txt`: `PluginLifecycle`, `CameraController`, `MovementController`, `CombatInput`, `ManualCombat`, `Targeting`, `UIInputContext`, `PingWheel`, `PingContext`, `SquadCommandBridge`, `CompanionDialogue`.

Default binds (all provisional): WASD, mouse look, LMB attack, hold RMB block, F1 direct control, F2 camera, hold Q ping, Esc cancel, Alt free cursor.

## FCS vs native

- **FCS `.mod`**: items, squads, dialogue packages, world data — for companion dialogue content once native commands exist.
- **Native plugin**: camera, input, OGRE camera node, calling game movement/combat/AI.

Do not fake dialogue by overlay-only menus if FCS dialogue can issue the same orders; overlay is the fallback.

## Additional resources

- Build and loader details: [architecture.md](architecture.md)
- Product spec: `docs/SPEC_RU.md`
- Technical plan: `KFPC_Kenshi_First_Person_Combat/docs/TECHNICAL_PLAN_RU.md`
