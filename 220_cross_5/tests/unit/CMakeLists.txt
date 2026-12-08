cmake_minimum_required(VERSION 3.16)

project(goen220_tracker_math_host_tests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# Pure host build: no Qt6, no QEMU, no cross compiler, no OpenCV needed.
set(TRACKER_ADAPTER_SRC_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app/gpf/tracker_adapter")
set(GPF_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app/gpf")

add_executable(tracker_math_tests
    main.cpp
    test_harness.cpp
    test_harness.hpp
    white_box.hpp
    white_box_pid.cpp
    white_box_adapter.cpp
    test_pid_regulator.cpp
    "${GPF_SRC_DIR}/Pid.cpp"
    test_old_pid.cpp
    test_slew_rate_limiter.cpp
    test_simple_exponential_filter.cpp
    test_tracker_adapter.cpp
    test_control_improvements.cpp
)

target_include_directories(tracker_math_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${TRACKER_ADAPTER_SRC_DIR}"
    "${GPF_SRC_DIR}"
)

target_compile_options(tracker_math_tests PRIVATE -Wall -Wextra)

enable_testing()
add_test(NAME tracker_math COMMAND tracker_math_tests)
set_tests_properties(tracker_math PROPERTIES OUTPUT_ON_FAILURE TRUE)

# ── Автотюнер: замкнутый контур с моделью ГСП на хосте (без Qt/железа) ──
add_executable(auto_tuner_tests
    test_auto_tuner.cpp
    "${GPF_SRC_DIR}/auto_tuner.cpp"
)
target_include_directories(auto_tuner_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
    "${GPF_SRC_DIR}"
)
add_test(NAME auto_tuner COMMAND auto_tuner_tests)
set_tests_properties(auto_tuner PROPERTIES OUTPUT_ON_FAILURE TRUE)

# ── Расследование знака: трекер едет к цели, виртуальный контур — по кругу ──
add_executable(sign_chain_tests
    test_sign_chain.cpp
)
target_include_directories(sign_chain_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
)
add_test(NAME sign_chain COMMAND sign_chain_tests)
set_tests_properties(sign_chain PROPERTIES OUTPUT_ON_FAILURE TRUE)

# ── Воспроизведение ухода в ±180 на РЕАЛЬНОМ TrackerAdapter ────────────
add_executable(autotune_loop_tests
    test_autotune_loop.cpp
    white_box_adapter.cpp
    white_box_pid.cpp
)
target_include_directories(autotune_loop_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
    "${TRACKER_ADAPTER_SRC_DIR}"
    "${GPF_SRC_DIR}"
)
add_test(NAME autotune_loop COMMAND autotune_loop_tests)
set_tests_properties(autotune_loop PROPERTIES OUTPUT_ON_FAILURE TRUE)

# ── Декодирование UART-кадров: доказательство, что старый grep терял 0x03 ──
add_executable(uart_decode_tests
    test_uart_decode.cpp
)
target_include_directories(uart_decode_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
)
add_test(NAME uart_decode COMMAND uart_decode_tests)
set_tests_properties(uart_decode PROPERTIES OUTPUT_ON_FAILURE TRUE)

# ── Трапецеидальный профиль скорости: локальная эталонная модель контракта ГСП ──
add_executable(trapezoid_tests
    test_trapezoid.cpp
)
target_include_directories(trapezoid_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
)
add_test(NAME trapezoid COMMAND trapezoid_tests)
set_tests_properties(trapezoid PROPERTIES OUTPUT_ON_FAILURE TRUE)

# ── Детерминированные метрики качества PID (без wall clock / random) ──────
add_executable(pid_quality_tests
    test_pid_quality.cpp
    white_box_pid.cpp
    white_box_adapter.cpp
)
target_include_directories(pid_quality_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
    "${TRACKER_ADAPTER_SRC_DIR}"
    "${GPF_SRC_DIR}"
)
target_compile_options(pid_quality_tests PRIVATE -Wall -Wextra)
add_test(NAME pid_quality COMMAND pid_quality_tests)
set_tests_properties(pid_quality PROPERTIES OUTPUT_ON_FAILURE TRUE)

# ── Режим демпфирования AUTO/TUNE → SETPOS: персистентность и nearCenter ──
# Новый режим — часть AutotuneConfig/AutotuneResult и ErrorStepGains;
# проверяем, что он не теряется при resetControlState()/пересоздании адаптера.
add_executable(velocity_damping_tests
    test_velocity_damping.cpp
    test_harness.cpp
    "${GPF_SRC_DIR}/auto_tuner.cpp"
    "${TRACKER_ADAPTER_SRC_DIR}/vdb_vrt_tracker_adapter_impl.cpp"
    "${TRACKER_ADAPTER_SRC_DIR}/pid_regulator.cpp"
)
target_include_directories(velocity_damping_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
    "${TRACKER_ADAPTER_SRC_DIR}"
    "${GPF_SRC_DIR}"
)
target_compile_options(velocity_damping_tests PRIVATE -Wall -Wextra)
add_test(NAME velocity_damping COMMAND velocity_damping_tests)
set_tests_properties(velocity_damping PROPERTIES OUTPUT_ON_FAILURE TRUE)

# ── Jerk-limited 7-phase S-curve on the REAL MotionProfile class ────────
add_executable(motion_profile_tests
    test_motion_profile.cpp
    "${GPF_SRC_DIR}/motion_profile.cpp"
)
target_include_directories(motion_profile_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
    "${GPF_SRC_DIR}"
)
target_compile_options(motion_profile_tests PRIVATE -Wall -Wextra)
add_test(NAME motion_profile COMMAND motion_profile_tests)
set_tests_properties(motion_profile PROPERTIES OUTPUT_ON_FAILURE TRUE)

# ── PositionController (ТЗ SetPos/HoldPos 1.2): РЕАЛЬНЫЙ position_controller.cpp ──
# identity/scale/invert, minDeg..maxDeg clamp + clamped, запрещённые зоны,
# sign error = targetPid - actualDeg, границы ==min/==max НЕ clamped.
add_executable(position_controller_tests
    test_position_controller.cpp
    "${GPF_SRC_DIR}/position_controller.cpp"
)
target_include_directories(position_controller_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
    "${GPF_SRC_DIR}"
)
target_compile_options(position_controller_tests PRIVATE -Wall -Wextra)
add_test(NAME position_controller COMMAND position_controller_tests)
set_tests_properties(position_controller PROPERTIES OUTPUT_ON_FAILURE TRUE)

# ── Большие перемещения SETPOS: РЕАЛЬНЫЕ MotionProfile + PositionController ──
# Таблица T_yaw/T_pitch/ΔT и жёсткие инварианты посадки/лимитов/осей.
add_executable(large_move_tests
    test_large_move.cpp
    "${GPF_SRC_DIR}/motion_profile.cpp"
    "${GPF_SRC_DIR}/position_controller.cpp"
)
target_include_directories(large_move_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
    "${GPF_SRC_DIR}"
)
target_compile_options(large_move_tests PRIVATE -Wall -Wextra)
add_test(NAME large_move COMMAND large_move_tests)
set_tests_properties(large_move PROPERTIES OUTPUT_ON_FAILURE TRUE)

# ── Согласованность модели ГСП с валидными замерами платы (детерминировано) ──
# Только provenance/константы: НЕ проверяет пороги времени (R22 остаётся открытым).
add_executable(platform_model_consistency_tests
    test_platform_model_consistency.cpp
)
target_include_directories(platform_model_consistency_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
)
target_compile_definitions(platform_model_consistency_tests PRIVATE
    GOEN220_SIM_CORE_JS="${CMAKE_CURRENT_SOURCE_DIR}/../visualization/sim_core.js"
    GOEN220_ROUND2_JSON="${CMAKE_CURRENT_SOURCE_DIR}/data/model_round2.json"
    GOEN220_INSERVICE_JSON="${CMAKE_CURRENT_SOURCE_DIR}/data/platform_model.json"
)
target_compile_options(platform_model_consistency_tests PRIVATE -Wall -Wextra)
add_test(NAME platform_model_consistency COMMAND platform_model_consistency_tests)
set_tests_properties(platform_model_consistency PROPERTIES OUTPUT_ON_FAILURE TRUE)

# ── Аудит ДВУХ реальных источников констант: R26 offline vs in-service ─────
# Проверяет структуру {value,valid,measured,fitted,n,reason,source}, что
# невалидные поля не подставлены как измерения, и что conflicting поля явно
# помечены. valid=true при n<3 => честный FAIL. Никаких порогов/значений.
add_executable(model_sources_tests
    test_model_sources.cpp
)
target_include_directories(model_sources_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
)
target_compile_definitions(model_sources_tests PRIVATE
    GOEN220_ROUND2_JSON="${CMAKE_CURRENT_SOURCE_DIR}/data/model_round2.json"
    GOEN220_INSERVICE_JSON="${CMAKE_CURRENT_SOURCE_DIR}/data/platform_model.json"
    GOEN220_SIM_CORE_JS="${CMAKE_CURRENT_SOURCE_DIR}/../visualization/sim_core.js"
)
target_compile_options(model_sources_tests PRIVATE -Wall -Wextra)
add_test(NAME model_sources COMMAND model_sources_tests)
set_tests_properties(model_sources PROPERTIES OUTPUT_ON_FAILURE TRUE)

# ── Срыв захвата: первый кадр = реальный ноль, дрейф-биас под гейтом ───────
# РЕАЛЬНЫЙ TrackerAdapter (white_box_adapter.cpp компилирует исходный .cpp),
# отдельный sink различает onTrackerSpeed() и onTrackerLoss().
add_executable(tracking_loss_tests
    test_tracking_loss.cpp
    white_box_adapter.cpp
    white_box_pid.cpp
)
target_include_directories(tracking_loss_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
    "${TRACKER_ADAPTER_SRC_DIR}"
    "${GPF_SRC_DIR}"
)
target_compile_options(tracking_loss_tests PRIVATE -Wall -Wextra)
add_test(NAME tracking_loss COMMAND tracking_loss_tests)
set_tests_properties(tracking_loss PROPERTIES OUTPUT_ON_FAILURE TRUE)

# ── Комплексная идентификация платформы: РЕАЛЬНЫЕ PlatformIdentifier и
#    SettingsManager на хосте, подставной sink (без платы/UART). Проверяет
#    SET_LIMITS, коридор ≥40°, finally-restore, детекторы аппаратных лимитов,
#    честный vmax и round-trip PlatformModel.Valid через temp config.ini.
find_package(Qt6 COMPONENTS Core Network REQUIRED)

# ── Keep-alive дрейфа: свежая команда движения не затирается, интервал 200 мс ──
# РЕАЛЬНЫЕ хелперы из GyroPlatformHandler.h + trackerDriftBiasAllowed.
add_executable(keepalive_tests
    test_keepalive.cpp
)
target_include_directories(keepalive_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app"
    "${GPF_SRC_DIR}"
)
target_link_libraries(keepalive_tests PRIVATE Qt6::Core)
target_compile_options(keepalive_tests PRIVATE -Wall -Wextra)
add_test(NAME keepalive COMMAND keepalive_tests)
set_tests_properties(keepalive PROPERTIES OUTPUT_ON_FAILURE TRUE)

set(CMAKE_AUTOMOC ON)
add_executable(platform_identifier_tests
    test_platform_identifier.cpp
    "${GPF_SRC_DIR}/platform_identifier.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app/settingsmanager.cpp"
)
target_include_directories(platform_identifier_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app/gpf"
)
target_link_libraries(platform_identifier_tests PRIVATE Qt6::Core)
target_compile_options(platform_identifier_tests PRIVATE -Wall -Wextra)
add_test(NAME platform_identifier COMMAND platform_identifier_tests)
set_tests_properties(platform_identifier PROPERTIES OUTPUT_ON_FAILURE TRUE)
# Отдельный прогон новых эстиматоров (quality/повторяемость/STATUS/drift/vmax).
add_executable(platform_identifier_quality_tests
    test_platform_identifier.cpp
    "${GPF_SRC_DIR}/platform_identifier.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app/settingsmanager.cpp"
)
target_include_directories(platform_identifier_quality_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app/gpf"
)
target_link_libraries(platform_identifier_quality_tests PRIVATE Qt6::Core)
target_compile_options(platform_identifier_quality_tests PRIVATE -Wall -Wextra)
add_test(NAME platform_identifier_quality COMMAND platform_identifier_quality_tests quality)
set_tests_properties(platform_identifier_quality PROPERTIES OUTPUT_ON_FAILURE TRUE)

# ── Нативный STATUS-эстиматор accel/slew/a_real + порог плато vmax (агент B) ──
# Тот же файл тестов в изолированном режиме "motion": квантованный 62 Гц поток,
# 12.5 Гц пульсация, резонансный хвост, ≥3 фронта, гейты n/разброс/R² и
# ≥5 последовательных уставок плато vmax. Ни платы, ни 100 Гц RX не требуется.
add_executable(platform_status_motion_tests
    test_platform_identifier.cpp
    "${GPF_SRC_DIR}/platform_identifier.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app/settingsmanager.cpp"
)
target_include_directories(platform_status_motion_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app/gpf"
)
target_link_libraries(platform_status_motion_tests PRIVATE Qt6::Core)
target_compile_options(platform_status_motion_tests PRIVATE -Wall -Wextra)
add_test(NAME platform_status_motion COMMAND platform_status_motion_tests motion)
set_tests_properties(platform_status_motion PROPERTIES OUTPUT_ON_FAILURE TRUE)
set(CMAKE_AUTOMOC OFF)

# ── Bridge: реальный SettingsManager + PlatformConnector (mock/board, SKIP) ──
set(CMAKE_AUTOMOC ON)
add_executable(platform_model_bridge_tests
    test_platform_model_bridge.cpp
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app/settingsmanager.cpp"
    "${GPF_SRC_DIR}/platform_identifier.cpp"
)
target_include_directories(platform_model_bridge_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app"
    "${GPF_SRC_DIR}"
)
target_link_libraries(platform_model_bridge_tests PRIVATE Qt6::Core Qt6::Network)
target_compile_options(platform_model_bridge_tests PRIVATE -Wall -Wextra)
add_test(NAME platform_model_bridge COMMAND platform_model_bridge_tests)
set_tests_properties(platform_model_bridge PROPERTIES OUTPUT_ON_FAILURE TRUE)
set(CMAKE_AUTOMOC OFF)

# ── VISCA-сессия: connect →shutdown/disconnect→ connect на РЕАЛЬНЫХ классах ──
# Порт подменён детерминированным stub'ом (как в tests/ev9500_visca), плата не нужна.
# Проверяет, что адресация VISCA не портится при завершении и что штатный
# disconnect не маскируется под "10 неудач UART" (ложный рестарт пайпа).
set(CMAKE_AUTOMOC ON)
add_executable(visca_reconnect_tests
    test_visca_reconnect.cpp
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app/ev9500m/camera_ev9500m.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app/ev9500m/camera_ev9500m_worker.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app/ev9500m/visca/libvisca.cpp"
)
target_include_directories(visca_reconnect_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app/ev9500m"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app/ev9500m/visca"
)
target_link_libraries(visca_reconnect_tests PRIVATE Qt6::Core)
target_compile_options(visca_reconnect_tests PRIVATE -Wall -Wextra)
add_test(NAME visca_reconnect COMMAND visca_reconnect_tests)
set_tests_properties(visca_reconnect PROPERTIES OUTPUT_ON_FAILURE TRUE)
set(CMAKE_AUTOMOC OFF)
