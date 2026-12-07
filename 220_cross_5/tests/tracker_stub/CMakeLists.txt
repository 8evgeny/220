cmake_minimum_required(VERSION 3.16)
project(goen220_tracker_stub LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "" FORCE)
endif()

# Software/src/app/track -- реальный trsh_wrapper.cpp и tracshats/trac_api.hpp
set(TRACK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app/track")
# Реальный контур управления (PID + адаптер) для сценария с флагами.
set(ADAPTER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../src/app/gpf/tracker_adapter")

find_package(PkgConfig REQUIRED)
pkg_check_modules(OPENCV4 REQUIRED IMPORTED_TARGET opencv4)

set(STUB_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/trac_stub.cpp")
set(STUB_HEADERS "${CMAKE_CURRENT_SOURCE_DIR}/trac_stub.hpp")

# Заглушка как разделяемая библиотека с "правильным" именем реального бэкенда.
add_library(tracshats_stub SHARED ${STUB_SOURCES} ${STUB_HEADERS})
target_include_directories(tracshats_stub PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}" "${TRACK_DIR}")
target_link_libraries(tracshats_stub PUBLIC PkgConfig::OPENCV4)
set_target_properties(tracshats_stub PROPERTIES OUTPUT_NAME tracshats_stub)

# Та же заглушка статически (по умолчанию именно она линкуется в тест).
add_library(tracshats_stub_static STATIC ${STUB_SOURCES} ${STUB_HEADERS})
target_include_directories(tracshats_stub_static PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}" "${TRACK_DIR}")
target_link_libraries(tracshats_stub_static PUBLIC PkgConfig::OPENCV4)
set_target_properties(tracshats_stub_static PROPERTIES OUTPUT_NAME tracshats_stub)

option(TRACKER_STUB_USE_SHARED
       "Линковать тест с libtracshats_stub.so вместо статической заглушки" OFF)

# Реальный исходник обёртки + тест, НИКАКОЙ Qt и lib_trac_tmml_8_CL.so.
add_executable(test_tracker_stub
    test_tracker_stub.cpp
    "${TRACK_DIR}/trsh_wrapper.cpp"
    "${ADAPTER_DIR}/pid_regulator.cpp"
    "${ADAPTER_DIR}/vdb_vrt_tracker_adapter_impl.cpp")
target_include_directories(test_tracker_stub PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}" "${TRACK_DIR}" "${ADAPTER_DIR}")
if(TRACKER_STUB_USE_SHARED)
    target_link_libraries(test_tracker_stub PRIVATE tracshats_stub)
else()
    target_link_libraries(test_tracker_stub PRIVATE tracshats_stub_static)
endif()

enable_testing()
add_test(NAME tracker_stub COMMAND test_tracker_stub)
