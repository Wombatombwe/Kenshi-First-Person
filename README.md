# Kenshi First Person (KFPC)

Нативный OGRE-плагин для Kenshi 1.0.68 (Steam build 13871665): вид от первого и третьего лица,
WASD, ручной бой (ЛКМ — одна атака, удержание ПКМ — блок), приказы спутникам и радиальное меню пингов.

**Статус:** диагностическая стадия (этап 2). Плагин грузится, проверяет версию игры и сигнатуры,
регистрирует OGRE frame listener и ищет указатель на выбранного персонажа. Камера, движение и бой
ещё не реализованы, мод не играбелен.

- Спецификация: [docs/SPEC_RU.md](docs/SPEC_RU.md)
- План: [docs/TECHNICAL_PLAN_RU.md](docs/TECHNICAL_PLAN_RU.md)
- Аудит версии и результаты тестов: [docs/VERSION_AUDIT.md](docs/VERSION_AUDIT.md)
- Текущий статус: [docs/STATUS_RU.md](docs/STATUS_RU.md)

## Сборка

Нужен Visual Studio с компонентом «Desktop development with C++». Запустить `build.bat`,
результат — `build/KFPC_x64.dll`.

## Установка (вручную)

1. Скопировать `build/KFPC_x64.dll` и `config/KFPC.ini.example` (как `KFPC.ini`) в папку игры.
2. Добавить строку `Plugin=KFPC_x64` в `Plugins_x64.cfg` (файл должен остаться в ASCII).
3. Лог: `<папка игры>/logs/KFPC.log`.
