# KFPC architecture notes

## Confirmed install

```
C:\Gamesteam\steamapps\common\Kenshi
kenshi_x64.exe
Plugins_x64.cfg          # Plugin=RenderSystem_Direct3D11_x64, ParticleUniverse, Terrain
resources.cfg
OgreMain_x64.dll
MyGUIEngine_x64.dll
OIS64.dll
PhysX*.dll
steam_api64.dll
mods\                    # vanilla readme only
```

Steam `appmanifest_233860.acf`: `buildid` 13871665, depot 233861, ~12.3 GB.

Local `changelog.txt` ends at 1.0.64 / FCS 2.15; the **running Steam build is 1.0.68** (free camera `;`). Do not use changelog last-header as the exe version.

## Loader paths

### Standalone OGRE plugin (preferred for this Steam install)

1. Build `KFPC_x64.dll` (x64, matching CRT/OGRE plugin ABI as discovered from a licensed base).
2. Place DLL + config folder in game root (copy from workspace artifacts).
3. Add `Plugin=KFPC_x64` to `Plugins_x64.cfg`.
4. Uninstall = remove the line and files.

RE_Kenshi, if installed later, is typically listed **first** in `Plugins_x64.cfg`. KFPC must coexist: no exclusive detours, version table for 1.0.68 and 1.0.65.

### RE_Kenshi plugin

- Docs: https://github.com/BFrizzleFoShizzle/RE_Kenshi
- API reconstruction: https://github.com/BFrizzleFoShizzle/KenshiLib (GPLv3)
- Examples: https://github.com/BFrizzleFoShizzle/KenshiLib_Examples
- Toolchain: VS 2019+ **with VC++ 2010 x64**; RELEASE only (DEBUG currently broken upstream)
- Boost 1.60.0; KenshiLib hook system; MyGUI UI-thread only

Do not compile or vendor these until license + toolchain are accepted in the workspace.

## Behavioral references (not source)

KenshiFP (Nexus 2063) proves FP + WASD via OGRE plugin is viable on 1.0.68/1.0.65:

- Camera on head bone, animation/ragdoll follow
- Native pathfinding for WASD
- Cursor release on UI
- Standalone `Plugin=` vs RE_Kenshi mod-folder edition

KFPC additionally requires: Skyrim-style **third person**, **manual melee** (single LMB, hold RMB block), **ping wheel**, **companion orders**. Do not copy KenshiFP binaries or source without a license check recorded in the workspace.

## Integration points (discover, then pin in workspace)

Do not fill this list with guessed symbols. After audit of a licensed base, record:

- plugin lifecycle / version detection
- input capture vs MyGUI / OIS
- camera transform / bone
- native move request
- attack request + block press/release
- selected character + squad AI orders
- UI/loading/knockout reset

## Test matrix (must pass before calling a build “working”)

New game and existing save; outdoors and interiors; LMB in/out of range; RMB hold/release; KO and stagger; inventory/map/trade/dialogue; character swap; zone transition; squad AI while player is in direct control; menu then reload.
