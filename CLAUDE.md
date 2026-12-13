# KFPC — Kenshi First Person Combat (agent rules)

Native standalone OGRE plugin (`KFPC_x64.dll`) for Kenshi 1.0.68 Steam (build 13871665):
first/third person camera, WASD, one-press LMB attack, hold-RMB block, companion orders, ping wheel.

## Paths

| Role | Path | Rule |
|---|---|---|
| Repo / workspace | `C:\Cursor Kenshi\Kenshi-First-Person` | All sources, docs, configs, build scripts |
| Game install | `C:\Gamesteam\steamapps\common\Kenshi` | **Read-only reference.** Never write, copy into, or edit files there. Installing a build is done by the user, or only after the user explicitly asks in that session |
| Legacy workspace | `C:\Cursor Kenshi\KFPC_Kenshi_First_Person_Combat`, `C:\Cursor Kenshi\Codex` | Old pre-repo copy; history only |

## Build

`build.bat` (MSVC x64, VS 2026, Windows SDK 10.0.26100) → `build/KFPC_x64.dll`, linked `/MT`.
`build/` is ignored by git.

## Hard rules

- Do not invent RVAs, signatures, struct offsets or SDK headers. Every address must be measured on the 1.0.68 exe
  or taken from a licence-checked source and recorded in `docs/VERSION_AUDIT.md`.
- Unknown exe fingerprint → log and disable all hooks.
- No teleport, no HP/stat edits, no save format changes. Use native locomotion, combat and AI.
- Manual control only for the selected character; squad keeps vanilla AI.
- Combat mouse input is suspended while any UI (inventory, map, trade, dialogue, menus) is open.
- `Plugins_x64.cfg` must stay ASCII/CRLF (a UTF-8 rewrite crashed Kenshi in `MSVCR100.dll`).
- Do not copy code from RE_Kenshi / KenshiLib (GPLv3) or KenshiFP without the user accepting the licence.

## Docs

- `docs/SPEC_RU.md` — product spec (from the original `План.txt`)
- `docs/TECHNICAL_PLAN_RU.md` — staged technical plan
- `docs/VERSION_AUDIT.md` — measured 1.0.68 profile and every live test result
- `docs/STATUS_RU.md` — current status summary
- `docs/IMPLEMENTATION_LOG.md` — chronological dev log from the pre-repo phase
- `research/logs/` — raw live `KFPC.log` captures
