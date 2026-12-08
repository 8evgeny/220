# План агентов: финальные исправления и комплексные тесты проекта

## Фаза A — исправление оставшихся дефектов (параллельно, зоны не пересекаются)

| Агент | Зона владения | Задача | Критерий готовности |
|---|---|---|---|
| A1 | `Software/src/app/settingsmanager.{h,cpp}`, `Software/prebuild/config.ini` | Единый писатель конфига: сохранять комментарии/отступы, плоскую структуру `[General]`, атомарную замену temp+rename, mutex; добавить ключи `GyroPlatform.Status_Poll_MS=50`, `GyroPlatform.Response_Timeout_MS=30` | Кросс-сборка; round-trip конфига без дублей и потери комментариев |
| A2 | `Software/src/app/gst_wrapper.{h,cpp}` | Watchdog stale: при TV-only (нет ИК в пайплайне) пересоздавать encode-пайплайн, а не перезапускать ИК-сервис; cooldown | Кросс-сборка; юнит-тест/логическая проверка ветвления |
| A3 | `Software/src/app/main_app.{h,cpp}` | Использовать ключи A3 вместо хардкода `setTimeoutWaitingResponse(10)` / `setTimeBetweenStatusRequests(10)` | Кросс-сборка; значения по умолчанию 30/50 мс |

## Фаза B — комплексные тесты на весь проект

| Агент | Зона владения | Задача |
|---|---|---|
| B1 | `Software/tests/integration/` | Кросс-собранные Qt-интеграционные тесты: SettingsManager (load/write round-trip), CMD_Parser (разбор пакетов), Telemetry (формы пакетов), FrameSlot (дедупликация),+GStreamer-строки пайплайна (без инстанцирования MPP) |
| B2 | `Software/tests/TEST_MATRIX.md`, `Software/tests/run_all.sh`, `Software/tests/CMakeLists.txt` | Сводная матрица покрытия всех модулей проекта и единый раннер (host + qemu-user) |

## Фаза C — верификация

1. `Software/tests/run_all.sh` — все host-тесты.
2. Кросс-сборка `Software/src/build` + `qemu-user` smoke с заглушками (`x265enc`, трекерный stub).
3. Аппаратные скрипты из `Software/tests/hardware/` — на плате (здесь только `bash -n`).

## Правила

- Агенты не меняют файлы вне своей зоны.
- Любая правка сопровождается сборкой и прогоном доступных тестов.
- Остатки рисков фиксируются в `Software/tests/ANALYSIS.md` (обновляется менеджером, не агентами).
