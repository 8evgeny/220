# ═══════════════════════════════════════════════════════════════════════════
#  Юнит-тесты демона goen220 (host-сборка, x86; железо не требуется).
#
#  Сборка и запуск (из Software/tests):
#    cmake -B build && cmake --build build && ctest --test-dir build --output-on-failure
#
#  Модули:
#    tracker_adapter   — vdb_vrt_tracker_adapter (PID/фильтры/контур)  [чистый C++]
#    pid               — gpf/Pid (старый трекерный ПИД)                [чистый C++]
#    ts_ring_buffer    — SPSC-кольцо MPEG-TS                            [чистый C++]
#    settingsmanager   — чтение/запись config.ini                       [Qt6 Core]
#    ev9500_visca      — VISCA-пакеты FCB-EV9500M + обёртка TVCamera      [Qt6 Core]
#                        (292 проверки по Command List даташита, порт stub)
# ═══════════════════════════════════════════════════════════════════════════
cmake_minimum_required(VERSION 3.16)
project(goen220_tests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(APP_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../src/app)

enable_testing()

# ─── tracker_adapter (свой CMakeLists) ───
add_subdirectory(tracker_adapter)

# ─── gpf/Pid ───
add_executable(test_pid
    pid/test_pid.cpp
    ${APP_DIR}/gpf/Pid.cpp)
target_include_directories(test_pid PRIVATE ${APP_DIR}/gpf)
add_test(NAME pid COMMAND test_pid)

# ─── TsRingBuffer (header-only) ───
add_executable(test_ts_ring_buffer
    ts_ring_buffer/test_ts_ring_buffer.cpp)
target_include_directories(test_ts_ring_buffer PRIVATE ${APP_DIR})
find_package(Threads REQUIRED)
target_link_libraries(test_ts_ring_buffer PRIVATE Threads::Threads)
add_test(NAME ts_ring_buffer COMMAND test_ts_ring_buffer)

# ─── EV9500M VISCA: проверка пакетов по Command List даташита ───
# Строковый порт подменяется stub'ом — железо не требуется.
find_package(Qt6 REQUIRED COMPONENTS Core)
add_executable(test_ev9500_visca
    ev9500_visca/test_visca_packets.cpp
    ${APP_DIR}/ev9500m/visca/libvisca.cpp
    ${APP_DIR}/ev9500m/camera_ev9500m.cpp)
set_target_properties(test_ev9500_visca PROPERTIES AUTOMOC ON)
target_include_directories(test_ev9500_visca PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${APP_DIR}/ev9500m
    ${APP_DIR}/ev9500m/visca)
target_link_libraries(test_ev9500_visca PRIVATE Qt6::Core)
add_test(NAME ev9500_visca COMMAND test_ev9500_visca)

# ─── SettingsManager (Qt6 Core) ───
find_package(Qt6 REQUIRED COMPONENTS Core)
add_executable(test_settingsmanager
    settingsmanager/test_settingsmanager.cpp
    ${APP_DIR}/settingsmanager.cpp)
target_include_directories(test_settingsmanager PRIVATE ${APP_DIR})
target_link_libraries(test_settingsmanager PRIVATE Qt6::Core)
add_test(NAME settingsmanager COMMAND test_settingsmanager)
