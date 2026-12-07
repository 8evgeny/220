# SIM-03: РЕАЛЬНЫЙ lib_trac_tmml_8_CL.so + синтетическое видео + автомат
# сопровождения (реальный TrackerAdapter + калиброванный GspPlant).
#
# Сборка НЕ подключается к Software/tests/CMakeLists.txt — собираем отдельно:
#   cmake -S Software/tests/tracker_video -B /tmp/opencode/tracker-video-build
#   cmake --build /tmp/opencode/tracker-video-build -j
# Запуск: см. run_qemu.sh в этом каталоге.
cmake_minimum_required(VERSION 3.16)

# Кросс-настройки ДО project(), иначе cmake defines host compiler как /usr/bin/c++.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_CXX_COMPILER /bin/aarch64-linux-gnu-g++-11)

project(real_tracker_video CXX)

# ── окружение гостя (всё переопределяется из CMake command line) ────────────
set(SYSROOT "/home/projects/goen-220/sysroot" CACHE PATH "aarch64 sysroot")
set(QT_STAGE "/home/projects/goen-220/qt_arm64_build/stage" CACHE PATH "Qt arm64 stage (только для LD_LIBRARY_PATH/rpath)")
set(TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.." CACHE PATH "Software/tests")
set(APP_DIR "${TESTS_DIR}/../src/app" CACHE PATH "Software/src/app")
set(REAL_TRACKER_SO "${APP_DIR}/lib/lib_trac_tmml_8_CL.so" CACHE FILEPATH "НАСТОЯЩИЙ aarch64 бэкенд трекера (не заглушка!)")
set(TRACKING_INI "${TESTS_DIR}/../prebuild/gst/tracking.ini" CACHE FILEPATH "INI, с которым демон запускал реальный трекер")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_SYSROOT "${SYSROOT}")
set(CMAKE_FIND_ROOT_PATH "${SYSROOT};${QT_STAGE}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

if(NOT EXISTS "${REAL_TRACKER_SO}")
    message(FATAL_ERROR "Нет реального .so: ${REAL_TRACKER_SO}")
endif()
if(NOT EXISTS "${TRACKING_INI}")
    message(FATAL_ERROR "Нет tracking.ini: ${TRACKING_INI}")
endif()

find_package(OpenCV 4 REQUIRED PATHS
    "${SYSROOT}/usr/lib/aarch64-linux-gnu/cmake/opencv4" NO_DEFAULT_PATH)

add_executable(test_real_tracker_video
    test_real_tracker_video.cpp
    "${APP_DIR}/track/trsh_wrapper.cpp"                              # РЕАЛЬНАЯ обёртка
    "${APP_DIR}/gpf/tracker_adapter/vdb_vrt_tracker_adapter_impl.cpp" # РЕАЛЬНЫй адаптер
    "${APP_DIR}/gpf/tracker_adapter/pid_regulator.cpp")

target_include_directories(test_real_tracker_video PRIVATE
    "${APP_DIR}/track"
    "${APP_DIR}/gpf/tracker_adapter"
    "${SYSROOT}/usr/include/opencv4")

target_compile_definitions(test_real_tracker_video PRIVATE
    GOEN220_TRACKING_INI="${TRACKING_INI}"
    GOEN220_REAL_SO="${REAL_TRACKER_SO}")

# ВАЖНО порядок: реальный .so ДО OpenCV, иначе linker не разрешит его
# неопределённые cv::KalmanFilter / cv::calcOpticalFlowPyrLK (они приходят
# из libopencv_video.so.406 гостевого sysroot).
target_link_libraries(test_real_tracker_video PRIVATE
    "${REAL_TRACKER_SO}"
    ${OpenCV_LIBS})

set_target_properties(test_real_tracker_video PROPERTIES
    BUILD_RPATH "${APP_DIR}/lib;${QT_STAGE}/lib;${SYSROOT}/usr/lib/aarch64-linux-gnu"
    INSTALL_RPATH "${APP_DIR}/lib;${QT_STAGE}/lib;${SYSROOT}/usr/lib/aarch64-linux-gnu")

# SIM-04: тот же стенд + РЕАЛЬНЫЙ Autotuner (опциональный режим --autotune).
add_executable(test_real_tracker_autotune_video
    test_real_tracker_autotune_video.cpp
    "${APP_DIR}/track/trsh_wrapper.cpp"
    "${APP_DIR}/gpf/auto_tuner.cpp"
    "${APP_DIR}/gpf/tracker_adapter/vdb_vrt_tracker_adapter_impl.cpp"
    "${APP_DIR}/gpf/tracker_adapter/pid_regulator.cpp")

target_include_directories(test_real_tracker_autotune_video PRIVATE
    "${APP_DIR}/track"
    "${APP_DIR}/gpf"
    "${APP_DIR}/gpf/tracker_adapter"
    "${SYSROOT}/usr/include/opencv4")

target_compile_definitions(test_real_tracker_autotune_video PRIVATE
    GOEN220_TRACKING_INI="${TRACKING_INI}"
    GOEN220_REAL_SO="${REAL_TRACKER_SO}")

target_link_libraries(test_real_tracker_autotune_video PRIVATE
    "${REAL_TRACKER_SO}"
    ${OpenCV_LIBS})

set_target_properties(test_real_tracker_autotune_video PROPERTIES
    BUILD_RPATH "${APP_DIR}/lib;${QT_STAGE}/lib;${SYSROOT}/usr/lib/aarch64-linux-gnu"
    INSTALL_RPATH "${APP_DIR}/lib;${QT_STAGE}/lib;${SYSROOT}/usr/lib/aarch64-linux-gnu")

message(STATUS "[SIM-03] real so   : ${REAL_TRACKER_SO}")
message(STATUS "[SIM-03] tracking  : ${TRACKING_INI}")
message(STATUS "[SIM-03] OpenCV    : ${OpenCV_VERSION}")
