cmake_minimum_required(VERSION 3.18)

# ── Кросс-сборка aarch64 Qt6 Core тестов ──────────────────────────────────
# Обычный вызов (см. run_all.sh / README.md):
#   cmake -S tests/integration -B /tmp/goen220-tests/integration \
#     -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
#     -DCMAKE_CXX_COMPILER=/bin/aarch64-linux-gnu-g++-11 \
#     -DCMAKE_SYSROOT=/home/projects/goen-220/sysroot \
#     -DCMAKE_PREFIX_PATH=/home/projects/goen-220/qt_arm64_build/stage
if(NOT CMAKE_SYSTEM_NAME)
    set(CMAKE_SYSTEM_NAME Linux CACHE STRING "" FORCE)
    set(CMAKE_SYSTEM_PROCESSOR aarch64 CACHE STRING "" FORCE)
endif()
if(NOT CMAKE_CXX_COMPILER)
    set(CMAKE_CXX_COMPILER "/bin/aarch64-linux-gnu-g++-11" CACHE FILEPATH "" FORCE)
endif()
set(GOEN220_SYSROOT "/home/projects/goen-220/sysroot" CACHE PATH "aarch64 sysroot")
set(QT_STAGE "/home/projects/goen-220/qt_arm64_build/stage" CACHE PATH "Qt6 aarch64 stage")
if(NOT CMAKE_SYSROOT)
    set(CMAKE_SYSROOT "${GOEN220_SYSROOT}" CACHE PATH "" FORCE)
endif()
# Программы (make, moc, qemu) берём с хоста, а не из sysroot.
set(CMAKE_FIND_ROOT_PATH "${GOEN220_SYSROOT};${QT_STAGE}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
# На хосте binfmt может пытаться запустить aarch64-тест без интерпретатора —
# проверяем только компиляцию/линковку; запуск идёт через qemu/run_user.sh.
if(NOT CMAKE_TRY_COMPILE_TARGET_TYPE)
    set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY CACHE STRING "" FORCE)
endif()
find_program(QEMU_AARCH64 NAMES qemu-aarch64 qemu-aarch64-static)
if(QEMU_AARCH64)
    set(CMAKE_CROSSCOMPILING_EMULATOR "${QEMU_AARCH64}" "-L" "${GOEN220_SYSROOT}")
endif()

project(goen220_integration_tests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "" FORCE)
endif()

list(PREPEND CMAKE_PREFIX_PATH "${QT_STAGE}")

# SerialPort/DBus нужны только ради заголовков, которые тянут cmd_parser/telemetry.
find_package(Qt6 6.5 REQUIRED COMPONENTS Core SerialPort DBus)
find_package(Threads REQUIRED)

# Реальные исходники демона — тестируем их, а не копии.
set(SRC_APP "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app")
set(ADAPTER_DIR "${SRC_APP}/gpf/tracker_adapter")

# moc той же версии Qt 6.7 (в stage его нет; используем хост-инструмент).
find_program(QT6_MOC NAMES moc
             HINTS "/CADs/Qt/6.7.0/gcc_64/libexec" "/CADs/Qt/6.10.3/gcc_64/libexec"
             REQUIRED)
message(STATUS "Qt6 moc (host): ${QT6_MOC}")
set(MOC_CMD_PARSER "${CMAKE_CURRENT_BINARY_DIR}/moc_cmd_parser.cpp")
add_custom_command(
    OUTPUT "${MOC_CMD_PARSER}"
    COMMAND "${QT6_MOC}"
            "-I${SRC_APP}"
            "-I${QT_STAGE}/include"
            "-I${QT_STAGE}/include/QtCore"
            "-I${GOEN220_SYSROOT}/usr/include/gstreamer-1.0"
            "-I${GOEN220_SYSROOT}/usr/include/glib-2.0"
            "-I${GOEN220_SYSROOT}/usr/lib/aarch64-linux-gnu/glib-2.0/include"
            "-I${GOEN220_SYSROOT}/usr/include/opencv4"
            "${SRC_APP}/cmd_parser.h"
            "-o" "${MOC_CMD_PARSER}"
    DEPENDS "${SRC_APP}/cmd_parser.h" "${SRC_APP}/telemetry.h"
    VERBATIM
)
set_source_files_properties("${MOC_CMD_PARSER}" PROPERTIES GENERATED TRUE)

find_library(OPENCV_CORE_LIBRARY NAMES opencv_core
             PATHS "${GOEN220_SYSROOT}/usr/lib/aarch64-linux-gnu"
                   "${GOEN220_SYSROOT}/usr/local/lib"
             REQUIRED)

add_executable(goen220_integration_tests
    main.cpp
    test_settings.cpp
    test_cmd_parser.cpp
    test_telemetry.cpp
    test_frame_slot.cpp
    test_pipeline_string_guard.cpp
    test_tracker_autotune_shift.cpp
    test_setpos_chain.cpp
    test_autotune_setpos_e2e.cpp
    test_large_move.cpp
    "${SRC_APP}/settingsmanager.cpp"
    "${SRC_APP}/cmd_parser.cpp"
    "${SRC_APP}/telemetry.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../unit/white_box_adapter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../unit/white_box_pid.cpp"
    "${SRC_APP}/gpf/auto_tuner.cpp"
    "${SRC_APP}/gpf/position_controller.cpp"
    "${SRC_APP}/gpf/motion_profile.cpp"
    "${MOC_CMD_PARSER}"
)

target_include_directories(goen220_integration_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../unit"
    "${SRC_APP}"
    "${SRC_APP}/track"
    "${SRC_APP}/gpf"
    "${ADAPTER_DIR}"
    "${QT_STAGE}/include"
    "${QT_STAGE}/include/QtCore"
    "${GOEN220_SYSROOT}/usr/include"
    "${GOEN220_SYSROOT}/usr/include/gstreamer-1.0"
    "${GOEN220_SYSROOT}/usr/include/glib-2.0"
    "${GOEN220_SYSROOT}/usr/lib/aarch64-linux-gnu/glib-2.0/include"
    "${GOEN220_SYSROOT}/usr/include/opencv4"
)

target_compile_definitions(goen220_integration_tests PRIVATE
    GOEN220_SRC_APP_DIR="${SRC_APP}"
)

target_link_libraries(goen220_integration_tests PRIVATE
    Qt6::Core
    Qt6::SerialPort
    Qt6::DBus
    "${OPENCV_CORE_LIBRARY}"
    Threads::Threads
)

enable_testing()
add_test(NAME goen220_integration COMMAND goen220_integration_tests)
set_tests_properties(goen220_integration PROPERTIES OUTPUT_ON_FAILURE TRUE)
