# Codex implementation workspace

Project: KFPC — Kenshi First Person Combat.

## Verified setup

- Game: Kenshi 1.0.68 Steam build 13871665.
- Workspace implementation: `KFPC_Kenshi_First_Person_Combat/`.
- Toolchain: Visual Studio Community 2026 NativeDesktop, MSVC x64 14.51, Windows 11 SDK 10.0.26100.
- Loader: standalone OGRE plugin through `Plugins_x64.cfg`; vanilla data and saves are not edited.
- Public MIT field notes are used as research/reference; third-party mod source has not been copied.

## Completed

- Fixed UTF-8 log-path conversion, PE/SHA-256 checks, and strict finite numeric INI parsing.
- Built and installed KFPC 0.1.3 and confirmed a real OGRE load and exact 1.0.68 fingerprint.
- Added five measured unique signature checks and GameWorld `.data` placement validation in 0.1.4.
- Confirmed live in Kenshi on 2026-10-27 00:07:41 that 0.1.4 passed the fingerprint gate, GameWorld section check, and all five unique signature checks.
- Current work adds an observation-only OGRE frame listener. It resolves exact exported OGRE functions, checks the first four base vtable entries against exports, and logs the first frame callback. It has no character, camera, input, combat, save, or world-state operations.
- Version 0.2.0-stage2-observer builds successfully. This observer still needs deployment and a real game log check.

## Current artifacts and evidence

- Current source: `KFPC_Kenshi_First_Person_Combat/src/`.
- Current build target: `KFPC_Kenshi_First_Person_Combat/build/KFPC_x64.dll`.
- Audit and measured profile: `KFPC_Kenshi_First_Person_Combat/docs/VERSION_AUDIT.md`.
- Game log: `C:\Gamesteam\steamapps\common\Kenshi\logs\KFPC.log`.
- Existing installed DLL is 0.1.4. Its backup is `KFPC_x64.dll.stage1-20261026`; the existing loader config backup is `Plugins_x64.cfg.kfpc-backup-20261026`.

## Next verification

Install 0.2.0 while preserving 0.1.4, launch Kenshi, and confirm the log reports both listener installation and `first frame callback received`. Then confirm clean listener removal if the game calls `dllStopPlugin`. Only after that should camera and movement code be added. Camera, WASD, manual combat, and squad features are not implemented; this build is not playable.

Update 2026-10-27: Installed 0.2.0 and launched Kenshi from Steam. The log confirms all 1.0.68 profile checks, listener registration, and the first actual frame callback at 00:15:19. The game process is still open. This confirms the passive OGRE callback path, not camera or movement integration. No gameplay or save state was changed. DLL hash is shared by workspace build and installed copy.

Update 2026-10-27: Build 0.2.1 adds a guarded, once-per-second read-only selected-character pointer probe after the existing 0.2.0 frame callback. The `Hand::getCharacter` call is SEH-guarded; the probe disables itself after an access fault. Build is not installed yet because the running Kenshi process has 0.2.0 loaded. Close the game before replacing the game-root DLL, then relaunch and inspect `KFPC.log` for probe states.

Live 0.2.1 check: at 00:23:19 the probe reached `Hand::getCharacter` with valid non-null PlayerInterface and focus-hand pointers and received null without an access violation. Screenshot/state inspection showed the Kenshi main menu, with no loaded save. Do not interpret this as a selected-character pass; next verify after a user-selected save is loaded. No save was loaded or changed.

Update 2026-10-27: user reports a new game is running. Current screenshot shows the live world and selected character, but the 0.2.1 log has no probe-state transition after the old main-menu null result. Therefore the null result is unresolved. Workspace build 0.2.2 adds a guarded raw 64-bit read/log of PlayerInterface+0x228 to help identify the selection state without assuming its type. It is not installed while 0.2.1 is loaded by the running game.

KFPC 0.2.2-stage2-selection-diagnostics compiled successfully. The user’s running game still has 0.2.1 loaded, so no replacement was attempted.

Deployment update: 0.2.2 is copied as `C:\Gamesteam\steamapps\common\Kenshi\KFPC_Diagnostics_x64.dll`; `Plugins_x64.cfg` now points to that plugin for the next launch. Original loader config is preserved at `Plugins_x64.cfg.kfpc-stage2-backup-20261027`. Current running game retains 0.2.1 in memory and was not closed.

Update: 0.2.2 now confirms the selection field changes from 0 in the main menu to 1 after Continue, but `Hand::getCharacter` still returns null for the same focus-hand pointer. Build 0.2.3-stage2-hand-trace adds guarded raw reads of PlayerInterface+0x220/+0x230 and the first word of the focus-hand object. It does not call new game methods. The active game currently runs 0.2.2; 0.2.3 is a workspace build pending deployment.
