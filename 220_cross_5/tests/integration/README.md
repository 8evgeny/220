# Интеграционные тесты (aarch64 / Qt6 Core / qemu-user)

Кросс-собранный бинарник `goen220_integration_tests` проверяет реальные исходники
демона без запуска GStreamer-графа:

| Файл | Модуль | Что проверяется |
|---|---|---|
| `test_settings.cpp` | `SettingsManager` | дефолты, qBound, whitelist плагина, режим углов, новые ключи `Status_Poll_MS`/`Response_Timeout_MS`, round-trip `writeSetting`/`writeAllSettings`, отсутствие дублей |
| `test_cmd_parser.cpp` | `CMD_Parser` | валидные/битые UDP-пакеты 516 байт, fuzz, TCP-фрагментация, что после мусора поток разбирает корректный пакет |
| `test_telemetry.cpp` | `Telemetry` | длины/преамбулы service/video пакетов, `Angle_Mode` signed/unsigned, IR FOV |
| `test_frame_slot.cpp` | `FrameSlot` | seqlock под 600 конкурентных записей, поверхностное `read()`, контракт `frameId` для дедупликации |
| `test_pipeline_string_guard.cpp` | `gst_wrapper.cpp` | только статический guard строки пайплайна (динамическая проверка невозможна без MPP/v4l2) |

Тест против публичного API: внутренний writer `SettingsManager` менялся параллельно
(агент A1), поэтому проверяются только `loadSettings()`, `writeSetting()`,
`writeAllSettings()` и публичные поля `settings_store`.

## Быстрый запуск

```bash
cd Software/tests
./run_all.sh                       # host unit + tracker_stub + qemu integration
SKIP_QEMU=1 ./run_all.sh           # только host-тесты
SKIP_INTEGRATION=1 ./run_all.sh    # без нового набора
```

## Ручная сборка и запуск

```bash
REPO=/home/projects/goen-220_firefly/project/goen220_rk3588_daemon
SYSROOT=/home/projects/goen-220/sysroot
QT_STAGE=/home/projects/goen-220/qt_arm64_build/stage
CXX=/bin/aarch64-linux-gnu-g++-11

cmake -S "$REPO/Software/tests/integration" -B /tmp/goen220-integration \
  -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
  -DCMAKE_CXX_COMPILER="$CXX" -DCMAKE_SYSROOT="$SYSROOT" \
  -DCMAKE_PREFIX_PATH="$QT_STAGE" \
  -DGOEN220_SYSROOT="$SYSROOT" -DQT_STAGE="$QT_STAGE"
cmake --build /tmp/goen220-integration -j

cd "$REPO/Software/tests/qemu"
QEMU_NO_STAGE=1 RUN_DIR=/tmp/goen220-integration-run \
  ./run_user.sh /tmp/goen220-integration/goen220_integration_tests
```

`add_test(NAME goen220_integration ...)` зарегистрирован; `ctest` сам по себе
запускает aarch64-бинарник через `CMAKE_CROSSCOMPILING_EMULATOR` (qemu-user).
Полное окружение (sysroot, Qt stage, подставные пути) задаётся `run_user.sh`,
поэтому предпочтительный путь — запуск через `run_all.sh` / `run_user.sh`.

Требования: кросс-компилятор `aarch64-linux-gnu-g++-11`, sysroot, Qt6 stage,
`qemu-aarch64-static`, хост-инструмент `moc` 6.7 (`/CADs/Qt/6.7.0/gcc_64/libexec/moc`).
OpenCV и GStreamer нужны только заголовками и `libopencv_core` из sysroot;
GStreamer-рантайм, MPP и GUI тестам не нужны.
