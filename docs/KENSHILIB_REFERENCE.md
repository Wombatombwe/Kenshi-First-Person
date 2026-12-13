# Справка по структурам из KenshiLib

Источник: https://github.com/BFrizzleFoShizzle/KenshiLib (GPLv3), заголовки `Include/kenshi/*.h`.
Код оттуда не копируется. Смещения ниже — гипотезы для 1.0.68: RVA функций в KenshiLib относятся к
другой сборке (например `hand::getCharacter` = `0x796E30` там и `0x79D410` в 1.0.68), а смещения полей
нужно подтверждать живым логом перед использованием.

## GameWorld
| Поле | Смещение | Статус в 1.0.68 |
|---|---|---|
| `PlayerInterface* player` | +0x580 | подтверждено (0.2.x) |

## PlayerInterface
| Поле | Смещение | Статус |
|---|---|---|
| `CameraClass* camera` | +0x30 | не проверено |
| `hand selectedCharacter` (встроенный объект, не указатель) | +0xF0 | 0.3.0 проверяет |
| `ogre_unordered_set<hand> selectedCharacters` | +0x208 | согласуется с наблюдениями +0x228/+0x240 |
| `hand selectedObject` | +0x248 | в логах 0.2.x там тот же vtable, что и в +0xF0 |

## hand
Есть vtable (+0x0), затем `type` +0x8, `container` +0xC, `containerSerial` +0x10, `index` +0x14, `serial` +0x18.
Значит 0.2.x, читая `PlayerInterface+0xF0` как указатель, получали адрес vtable и передавали его как `this`.

## CameraClass
`yaw` +0x18, `pitch` +0x1C, `initialised` +0x20, `objectCurrentlyFollowing` (hand) +0x28,
`center` (SceneNode*) +0x58, `camera` (Ogre::Camera*) +0x68, `node` (SceneNode*) +0x70,
`freeCameraMode` +0xBF. Методы: `update`, `followObject`, `getCameraNode`, `setFreeCameraMode`.
