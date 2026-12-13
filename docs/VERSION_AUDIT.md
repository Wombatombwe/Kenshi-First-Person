# Этап 0 — аудит версии (локальная Steam-установка)

Дата проверки: 2026-10-26

| Поле | Значение |
|---|---|
| Путь | `C:\Gamesteam\steamapps\common\Kenshi` |
| Exe | `kenshi_x64.exe`, ~36718592 байт, x64 |
| Steam appid | 233860 |
| Steam buildid | **13871665** |
| Версия | **Kenshi 1.0.68** (патч free camera `;`, 2024-04-01) |
| PE TimeDateStamp | `1711461789` (2024-03-26 14:03:09 UTC) |
| SizeOfImage | `36884480` |
| SHA256 | `A596AB4E407C67B58599C54FFB32DC1BF2B64510CDEBD3FA9359EF05A576AEB1` |
| OgreMain_x64.dll | кастомный OGRE 2.x (`ObjectMemoryManager`, `installPlugin`, `dllStartPlugin` у штатных плагинов) |
| RE_Kenshi | не установлен |
| `Plugins_x64.cfg` | D3D11 + ParticleUniverse + Terrain |
| `mods/` | пусто (только readme) |

`changelog.txt` в корне игры заканчивается на 1.0.64 / FCS 2.15 и **не** отражает 1.0.68. Для гейта версии использовать размер/хеш exe и Steam buildid, не последний заголовок changelog.

## Выбранный путь загрузки (черновик)

Standalone OGRE-плагин в `Plugins_x64.cfg` для 1.0.68. RE_Kenshi/KenshiLib — запасной путь (GPLv3, компилятор VS2010 x64).

Исходники чужих модов в репозиторий не копировались. Stage 1 DLL загрузилась в игре и прошла fingerprint gate.

## Дополнительная проверка ABI (2026-10-26)

- `dumpbin /exports` подтвердил, что штатные плагины Kenshi экспортируют `dllStartPlugin` и `dllStopPlugin`; текущие имена экспорта KFPC совпадают.
- Штатный `Plugin_Terrain_x64.dll` зависит от `OgreMain_x64.dll`, `MSVCP100.dll` и `MSVCR100.dll` и экспортирует классы C++ Kenshi/Ogre. Это подтверждает ABI-зависимость нативных интеграций, но **не** доказывает совместимость KFPC, собранного другим CRT/toolset.
- Заголовки Ogre и импортные библиотеки в установке не обнаружены. Камера, ввод и боевые интерфейсы всё ещё не подтверждены.
- Visual Studio Community 2026 дополнена workload `NativeDesktop` с рекомендуемыми компонентами: MSVC x64 14.51 и Windows 11 SDK 10.0.26100. Сборка `build.bat` прошла успешно.
- Артефакт Stage 1: `build/KFPC_x64.dll` (334848 байт, x64). `dumpbin` подтвердил экспорты `dllStartPlugin`/`dllStopPlugin`; зависимости DLL ограничены `bcrypt.dll` и `KERNEL32.dll`.
- Первая реальная компиляция выявила неверный порядок заголовков в `src/version.cpp`: `windows.h` должен подключаться до `bcrypt.h` для объявления системных типов.

Stage 1 установлен в локальную папку Kenshi: `KFPC_x64.dll`, `KFPC.ini`, запись `Plugin=KFPC_x64`. Исходный загрузчик сохранён как `Plugins_x64.cfg.kfpc-backup-20261026`. Хеш установленной DLL совпадает со сборкой.

Минимальный host подтвердил возврат из `dllStartPlugin`/`dllStopPlugin`. Позже запуск через Steam вызвал `dllStartPlugin` в Kenshi, прочитал `KFPC.ini` и распознал поддерживаемый fingerprint 1.0.68. Игровые хуки не устанавливаются.

## Профиль интеграции 1.0.68 (2026-10-27)

Кандидатные данные взяты из MIT-licensed field note об OGRE-плагине для Kenshi 1.0.68. Указанный в нём MD5 `8A03C256F0DA1555D9CCEB939B41530A` совпадает с локальным EXE. Исходный код чужого мода не копировался.

Локально прочитаны 16 байт по каждому опубликованному RVA. В `.text` локального EXE каждая последовательность встречается ровно один раз:

| Функция | RVA | Первые 16 байт |
|---|---:|---|
| `Hand::getCharacter` | `0x79D410` | `48 8B D1 48 8D 0D 76 6B 99 01 41 B0 01 E9 75 1A` |
| `CharMovement::setDirectMovement` | `0x333300` | `48 89 5C 24 08 57 48 83 EC 30 48 8B DA BA 02 00` |
| `CharMovement::setMovementMode` | `0x65F110` | `48 83 EC 28 89 91 78 03 00 00 83 FA 01 74 1A 33` |
| `Character::getPosition` | `0x5CE680` | `40 55 57 48 83 EC 48 83 B9 F8 02 00 00 00 48 8B` |
| `Character::playerMoveOrderDefault` | `0x5D22B0` | `48 89 6C 24 20 56 41 54 41 56 48 83 EC 60 48 8D` |

`GameWorld` RVA `0x2134110` falls inside the writable `.data` section. KFPC 0.1.4 validates the loaded executable's x64 PE, `.text`/`.data` sections, GameWorld RVA, and exact unique function signatures before any future hooks. This is a profile check only; it does not install hooks or call these functions.

Source: [First-person camera and WASD on vanilla Kenshi 1.0.68](https://github.com/rehan-remade/universal-modder/blob/main/knowledge/games/kenshi/first-person-camera-and-wasd-on-vanilla-kenshi-1-0-68-an-ogr.md); [repository MIT license](https://github.com/rehan-remade/universal-modder/blob/main/LICENSE).

## Deployment and live profile status (2026-10-27)

KFPC 0.1.4-stage1 is installed as `C:\Gamesteam\steamapps\common\Kenshi\KFPC_x64.dll`; its SHA-256 matches the workspace build (`06E8E20A55DA686DCF21BD98F7444DA02E5205AD67BA6EC4E4BFCD27B1484963`). The prior 0.1.3 DLL was retained as `KFPC_x64.dll.stage1-20261026`. The loader config backup is `Plugins_x64.cfg.kfpc-backup-20261026`.

The 2026-10-26 live log confirms the loader and fingerprint gate for 0.1.3 only. As of 2026-10-27, the log has not advanced, so live execution of 0.1.4's new signature profile is still pending. The Kenshi video settings launcher shown to the user is the normal pre-game launcher; pressing **OK** continues into the game. No camera, movement, or combat hooks are installed.

Дополнительная попытка запуска 2026-10-27: процесса/окна Kenshi не обнаружено. Прямой GUI-запуск не предоставил доступного окна; Steam `-applaunch 233860` вернул `Couldn't chdir into the install path`. Журнал остался без изменений, следовательно результат runtime-проверки 0.1.4 пока отсутствует.

## Live 0.1.4 profile result (2026-10-27 00:07:41 local)

The user launched and closed Kenshi. `logs/KFPC.log` now confirms that KFPC 0.1.4 loaded under OGRE, the exact 1.0.68 Steam fingerprint was accepted, `GameWorld` RVA `0x2134110` lies in writable `.data`, and all five measured function signatures matched exactly once. The session ended normally from the user's report; the log does not show `dllStopPlugin`.

## Stage 2 observer (2026-10-27)

KFPC 0.2.0-stage2-observer adds an observation-only OGRE frame listener. It resolves the exported Root singleton, add/remove methods, and FrameListener vtable; validates the first four vtable entries against the exported methods; and logs the first frame callback. It does not modify game or save state. The build succeeded. Live installation and callback verification are pending.

Live 0.2.0 observer result (2026-10-27 00:15:19 local): Kenshi accepted the launcher settings, entered its OGRE frame loop, and KFPC logged `OGRE frame observer: first frame callback received`. This confirms the exported function names, Root singleton, listener registration, and first callback on this installation. The current game process remains open. No game state was modified. `dllStopPlugin`/listener removal has not yet been observed.

## Следующий диагностический build — 0.2.1

Добавлен редкий (не чаще раза в секунду) read-only probe цепочки `GameWorld + 0x580 → PlayerInterface + 0xF0 → focus hand → Hand::getCharacter`. Адреса указаны в полевом исследовании для точного Kenshi 1.0.68, fingerprint и пять сигнатур проходят до включения callback. Чтение указателей проверяется через `VirtualQuery` и guarded read; вызов getter защищён SEH. После access violation probe отключается до перезапуска. Никакие методы перемещения/камеры/боя не вызываются.

0.2.1 собран, но ещё не установлен и не проверен в живом логе. Сейчас Kenshi работает с уже проверенной 0.2.0, и её DLL загружена процессом.

Live 0.2.1 result (2026-10-27 00:23:19 local): profile validation passed, the OGRE frame callback fired, and the selected-character probe reported `state=6` with non-null PlayerInterface and focus-hand pointers but a null result from `Hand::getCharacter`. The game window is at the main menu (no save loaded), so this is an expected no-selection state, not a character-pointer confirmation. The guarded call did not fault. No save was loaded or modified. Repeat the probe after a save is loaded before using Character methods.

## Диагностика после новой игры (2026-10-27)

Пользователь создал новую игру и оставил её в процессе. На текущем экране виден мир и персонаж. Журнал 0.2.1 всё ещё содержит прежний `state=6`/null из 00:23:19 (с главного меню) и не записал переход после загрузки новой игры. Следовательно вывод «null ожидаем, потому что персонаж не выбран» больше не подтверждён.

Подготовлена 0.2.2: она дополнительно безопасно читает и логирует 64-битное значение поля `PlayerInterface+0x228` вместе с chain state, не предполагая тип поля. Getter вызывается при наличии hand, как прежде. Новая версия пока не собрана/не установлена; 0.2.1 работает в открытой игре.

Update: KFPC 0.2.2-stage2-selection-diagnostics now builds successfully. It is a workspace artifact only; Kenshi is still running with 0.2.1, so the game-root DLL remains unchanged until the process is closed.

Deployment update: KFPC 0.2.2 is installed side-by-side as `KFPC_Diagnostics_x64.dll`; `Plugins_x64.cfg` now selects it for the next launch. Original config backup: `Plugins_x64.cfg.kfpc-stage2-backup-20261027`. The current process is still running the already-loaded 0.2.1 plugin; its state was not interrupted. On next launch, verify a fresh `KFPC 0.2.2-stage2-selection-diagnostics` header and the raw `selection_field_0x228` value.

## Дамп hand/selection для 0.2.3

После Continue в 0.2.2 зафиксированы `selection_field_0x228=1`, стабильный ненулевой focus hand и `Character=null`. Значение поля 0x228 меняется 0→1 при переходе из меню в сохранение. Для уточнения структуры 0.2.3 дополнительно читает и логирует 64-битные поля PlayerInterface+0x220/+0x230 и первый указатель focus hand. Чтение guarded; игровых методов не добавлено.

Live 0.2.3 result (2026-10-27 00:38:12 local): exact 1.0.68 fingerprint and all five signatures passed; OGRE frame callback fired. After Continue the world and selected character were visible. Probe changed `selection_field_0x228` from `0` at the main menu to `1`, while `selection_storage_0x220=0x10`, `selection_tail_0x230=0x8b2acc613f800000`, focus-hand/vtable remained stable, and `Hand::getCharacter` still returned null without a guarded fault. This confirms that the current PlayerInterface+0xF0 pointer is insufficient to obtain the selected Character. No gameplay methods were called and the loaded save was not intentionally modified.

## Диагностический build — 0.2.4

0.2.4-stage2-memory-window adds guarded, read-only qword windows for PlayerInterface `+0x1D0..+0x280` and focus-hand `+0x0..+0x80`, emitted when the observed chain or a fingerprint of those windows changes. It calls no additional game methods. Build succeeded. Installed side-by-side as `KFPC_MemoryWindow_x64.dll`; `Plugins_x64.cfg` selects it for the next launch and backup `Plugins_x64.cfg.kfpc-0.2.4-backup-20261027` preserves the previous config. Its first deployed build was preserved as `KFPC_MemoryWindow_x64.dll.pre-fingerprint-backup` before updating the fingerprint logic.

Live 0.2.4 result (2026-10-27 15:57 local): plugin/profile initialized and OGRE callback fired. After Continue, `PlayerInterface+0x238` changed from 0 to `0x10` and `+0x240` changed from 0 to `0x6d3c73f0`; `+0x248` and `+0x270` held the same focus-hand pointer. `Hand::getCharacter` still returned null. These are raw field observations; `+0x240` is not yet confirmed as a pointer. The session was closed after capture.

## Диагностика кандидата selection для 0.2.5

0.2.5-stage2-selection-candidate safely reads the raw value at `PlayerInterface+0x240` as a pointer candidate, logs its first qword, and emits a guarded `+0x0..+0x80` window if readable. The prior memory-window fingerprint was narrowed to the selection area to avoid repeated log entries from unrelated changing counters.

Live 0.2.5 result (2026-10-27 16:01:23 local): exact 1.0.68 profile and OGRE callback passed. In the loaded `Test` save, `PlayerInterface+0x240` became `0x72254590`. Its first qword was zero (no vtable), while `candidate+0x38` pointed to `0x72254610`, exactly `candidate+0x80`; the qwords at the candidate address were readable. `Hand::getCharacter` remained null. The selected-save session was closed after collecting the trace.

## Диагностика вложенной области для 0.2.6

0.2.6-stage2-selection-child follows only the guarded candidate's `+0x38` pointer and records the first qwords of that child region when readable. The value is treated as an untyped pointer candidate; no game methods are called.

Live 0.2.6 result (2026-10-27 16:04:29 local): exact profile and callback passed. In the loaded `Test` save, candidate `0x6a9f4e50` had first qword 0; its `+0x38` field pointed to readable `0x6a9f4ed0` (candidate `+0x80`). That child region's first qword was `0xd7c79440`. The getter still returned null. The session was closed; no gameplay commands were issued.

## Диагностика следующего уровня для 0.2.7

0.2.7-stage2-selection-leaf follows the child region's first qword as one additional untyped candidate and records a guarded qword window if readable. “First qword” terminology is used deliberately; no vtable/type has been established. Build and deployment succeeded; loaded-save verification remains pending.

Live 0.2.7 result (2026-10-27 16:11:09 local): exact 1.0.68 fingerprint, all five signatures, OGRE listener registration, and first frame callback passed. The main-menu probe logged no candidate (`PlayerInterface+0x240=0`) as expected for that state. UI input did not activate the Load Game dialog in this pass, so no loaded-save leaf trace was collected. Kenshi was closed afterward and the process is not running. `Plugins_x64.cfg` selects `KFPC_SelectionLeaf_x64`; the loaded-save test remains pending.

Live 0.2.7 loaded-save result (2026-10-27 16:16:52 local): the `Test` save loaded and the probe observed `selection_field_0x228=1`, candidate `0x6beb0e30`, and child `0x6beb0eb0` (`candidate+0x80`). The child's first qword was `0xd9558680`, which failed the guarded read as an address; it is retained as an untyped raw value and must not be treated as a Character pointer. `Hand::getCharacter` returned null without a fault. After collecting the trace, the game process was closed with its normal window-close request and verified absent. No movement or combat input was issued.

## Диагностический build — 0.2.8

Based on the 0.2.7 trace, 0.2.8 widens the guarded qword windows for the selection candidate and its `+0x38` child through offset `+0x180`. It no longer emits a separate window for the low, unreadable value in the child's first qword. This remains read-only diagnostics; it adds no gameplay calls. The build and live deployment succeeded; the loaded-save result follows.

Live 0.2.8 result (2026-10-27 16:21 local): the exact fingerprint, five signatures, listener, and first frame callback passed. The loaded `Test` save reported candidate `0x6e6d9ed0`, child `0x6e6d9f50` (`candidate+0x80`), and raw low value `0xd8d06e20` at child `+0x0`. The wider window exposed `candidate+0x148=0x6e6da060`, which equals `candidate+0x190`; child `+0xc8` repeats the same pointer. `Hand::getCharacter` remains null. The session was closed and process absence verified. The first attempted config rewrite in UTF-8 was associated with an APPCRASH in `MSVCR100.dll` before KFPC initialized; restoring the backup then rewriting the plugin line as ASCII allowed 0.2.8 to load. Avoid changing the game's config encoding.

## Диагностический build — 0.2.9

Version 0.2.9 widens guarded read-only windows to candidate `+0x280` and child `+0x200`, covering the observed internal pointer at candidate `+0x148 -> candidate+0x190`. The workspace build succeeded and was deployed for one launch attempt, but Kenshi APPCRASHed in `MSVCR100.dll` before `dllStartPlugin`; using the known-good 0.2.8 plugin filename did not change the result. Cause is undetermined. The game directory has been reverted to the 0.2.8 DLL and config, and the process is verified absent. No 0.2.9 loaded-save trace exists yet.

## Диагностический build — 0.3.0

0.2.x всегда читал `PlayerInterface+0xF0` как указатель и вызывал `Hand::getCharacter` по этому адресу. В логах это был стабильный адрес модуля, а `Character*` оставался null при `selection_count=1`. Thunk `getCharacter` (`mov rdx,rcx; lea rcx,[GameWorld-0x180]; mov r8b,1; jmp`) ожидает `this` = объект `hand`. 0.3.0 вызывает getter с `this = PlayerInterface+0xF0` (встроенное значение), без широких дампов 0.2.9. Камера и движение не добавляются.

Live 0.3.0 result (2026-12-13 21:45 local): exact profile and OGRE callback passed. Calling `Hand::getCharacter` with `this = PlayerInterface+0xF0` returned `0x1487f6b28` with RTTI `.?AVCharacterHuman@@` (state 8) once the loaded save finished loading; the old pointer path still returned null. This matches KenshiLib's `PlayerInterface::selectedCharacter` (embedded `hand`, which has a vtable at +0). **Selected Character access is confirmed on 1.0.68.**

## Диагностический build — 0.3.1

0.3.1-stage2-layout-probe keeps 0.3.0 and, once a Character is resolved, logs every 5 s (max 40 lines): `Character::getPosition` (RVA 0x5CE680, hidden return pointer ABI, SEH-guarded, disabled on fault), `Character+0x640` movement and `+0x648` body with RTTI names, and `PlayerInterface+0x30` CameraClass fields (yaw/pitch, center/node SceneNodes, Ogre::Camera*, free-camera flag). Offsets come from KenshiLib (see `docs/KENSHILIB_REFERENCE.md`) and are being verified here. Read-only apart from the getter call.

Live 0.3.1 result (2026-12-13 21:50 local): `Character::getPosition` (0x5CE680, hidden-return ABI) works and tracks walking (e.g. `(-50958.9,1519.8,3021.4)` → `(-50969.3,1517.69,3026.73)`). `Character+0x640` RTTI `CharMovement`, `+0x648` RTTI `CharBody` — KenshiLib offsets hold. `PlayerInterface+0x30` gives a CameraClass candidate, but KenshiLib's yaw/pitch (+0x18/+0x1C) stayed 0 while the user rotated the camera, so that layout is unconfirmed. RTTI names for OGRE objects were garbage because the type RVA was resolved against the exe instead of the vtable's module.

## Диагностический build — 0.3.2

0.3.2-stage2-camera-probe resolves RTTI against the module that owns the vtable and dumps CameraClass `+0x0..+0xC0` every 3 s (max 60 lines) to locate the rotation fields.

Live 0.3.2 result (2026-12-13 21:57 local): with RTTI resolved through the owning module, CameraClass `+0x58` and `+0x70` are `Ogre::SceneNode`, `+0x68` is `Ogre::Camera`; `+0x28` and `+0x80` hold `hand` values (same vtable as PlayerInterface+0xF0), and `+0xA4` tracks a height near the character's Y. The KenshiLib CameraClass layout therefore holds on 1.0.68. `yaw`/`pitch` at `+0x18/+0x1C` stayed 0 while rotating, so the view rotation is read from the OGRE nodes, not from these fields.

## Этап 3 — 0.4.0 камера от первого лица (прототип)

`src/camera.cpp`. По F6 (F2 в Kenshi — скорость игры) камера игры переносится к глазам выбранного персонажа:
- `Ogre::Camera*` = `PlayerInterface+0x30 → CameraClass+0x68`, проверяется по экспортированному vtable `??_7Camera@Ogre@@6BMovableObject@1@@`.
- Тело = `Character+0x448 → AnimationClass+0xA8` (`Ogre::Entity`, проверка по vtable), позиция глаз = derived position узла тела + `FirstPersonEyeHeight` (по умолчанию 17 ед., ~10.8 ед./м).
- Меняется только *локальная* позиция камеры под её узлом (игра переписывает узлы каждый кадр, но не локальную позицию камеры); near clip ставится в `FirstPersonNearClip`. Выход по F6 возвращает сохранённые значения.
- Ставится в `frameStarted` и в слоте 2 listener (`framePostAnimationUpdates`). Поворот пока остаётся за штатным управлением камерой.
- Все вызовы OGRE под SEH; при сбое функция камеры отключается до перезапуска. Настройки перечитываются при каждом включении.

Подход к камере взят из MIT-заметки (см. выше); код не копировался.

Live 0.4.0 result (2026-12-13 22:05 local): F6 moved the camera into the character's head (screenshots show the hair/beard from inside), restore on second F6 logged. `saved_local=(0,0,0)`, original near clip 5. The user reports the view trails the character while running.

## 0.4.1 — камера по кости головы

- Ищется кость `Bip01 Head` (перебор `Skeleton::getBone(index)` + `OldNode::getName`; имя сверяется с обоими вариантами раскладки `std::string` MSVC 2010).
- Глаза = позиция кости в пространстве entity × `_getParentNodeFullTransform` + `FirstPersonEyeOffset` (1.5 ед.) вверх. Без кости — прежняя схема с `FirstPersonEyeHeight`.
- `HideHeadInFirstPerson=1`: каждый кадр `OldBone::setBoneSize(0.01)` на кость головы (голова, волосы, борода).
- Трассировка движения 2 раза в секунду с меткой колбэка (`started`/`post_anim`), чтобы найти отставание при беге.
