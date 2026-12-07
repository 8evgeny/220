# Standalone test-only project.  Deliberately NOT included from Software/CMakeLists.txt
# so production / tracker_video / visualizer / other tests are untouched.
#
#   cmake -S Software/tests/opencl_gpu_bridge -B /tmp/opencode/ocl-bridge-build
#   cmake --build /tmp/opencode/ocl-bridge-build -j
#
# Primary targets:
#   opencl_arm_shim  -> libOpenCL.so.1  (ARM64, aarch64-linux-gnu-gcc)
#   gpu_server       -> host x86-64 OpenCL RPC server (host gcc)
#   bench_gpu        -> host x86-64 kernel profiler (same NVIDIA platform rule)
# plus smoke_arm (ARM64 smoke test binary).
cmake_minimum_required(VERSION 3.16)
project(goen220_opencl_gpu_bridge C)

set(AARCH64_GCC "aarch64-linux-gnu-gcc" CACHE STRING "ARM64 cross compiler")
set(AARCH64_SYSROOT "" CACHE PATH "Optional --sysroot for the ARM64 cross compiler")
set(BRIDGE_BUILD_DIR "${CMAKE_CURRENT_BINARY_DIR}" CACHE PATH
    "Where run.sh looks for libOpenCL.so.1 / gpu_server / smoke_arm")
# Staged ARM64 sysroot used by bench_mali: must contain
#   usr/include/CL/cl.h   and   usr/lib/aarch64-linux-gnu/libOpenCL.so.1
# measure_mali.sh populates it from the board with scp.
set(MALI_SYSROOT "${AARCH64_SYSROOT}" CACHE PATH
    "Staged ARM64 sysroot with guest libOpenCL.so.1 and CL headers")

set(SHIM_SO    "${BRIDGE_BUILD_DIR}/libOpenCL.so.1")
set(SMOKE_BIN  "${BRIDGE_BUILD_DIR}/smoke_arm")
set(SERVER_BIN "${BRIDGE_BUILD_DIR}/gpu_server")
set(BENCH_BIN "${BRIDGE_BUILD_DIR}/bench_gpu")
set(MALI_BENCH_BIN "${BRIDGE_BUILD_DIR}/bench_mali")

set(CROSS_FLAGS "")
if(AARCH64_SYSROOT)
  list(APPEND CROSS_FLAGS "--sysroot=${AARCH64_SYSROOT}")
endif()

# ---- target 1: ARM64 OpenCL shim -----------------------------------------
add_custom_command(
  OUTPUT "${SHIM_SO}"
  COMMAND ${AARCH64_GCC} -std=c11 -O2 -fPIC -shared -fvisibility=hidden
          ${CROSS_FLAGS}
          -I${CMAKE_CURRENT_SOURCE_DIR}
          ${CMAKE_CURRENT_SOURCE_DIR}/arm_shim/cl_arm_shim.c
          -Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/arm_shim/cl_arm_shim.map
          -Wl,-soname,libOpenCL.so.1
          -pthread
          -o ${SHIM_SO}
  DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/arm_shim/cl_arm_shim.c"
          "${CMAKE_CURRENT_SOURCE_DIR}/arm_shim/cl_arm_shim.map"
          "${CMAKE_CURRENT_SOURCE_DIR}/protocol.h"
  COMMENT "Cross-building ARM64 libOpenCL.so.1 shim"
  VERBATIM)
add_custom_target(opencl_arm_shim ALL DEPENDS "${SHIM_SO}")

# ---- target 2: host GPU server -------------------------------------------
add_executable(gpu_server "${CMAKE_CURRENT_SOURCE_DIR}/host_server/gpu_server.c")
target_include_directories(gpu_server PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
find_package(OpenCL QUIET)
if(OpenCL_FOUND)
  set(BRIDGE_OPENCL_LIBS OpenCL::OpenCL)
else()
  find_library(OPENCL_LIBRARY NAMES OpenCL)
  if(NOT OPENCL_LIBRARY)
    message(FATAL_ERROR "OpenCL ICD loader library not found")
  endif()
  set(BRIDGE_OPENCL_LIBS "${OPENCL_LIBRARY}")
endif()
target_link_libraries(gpu_server PRIVATE ${BRIDGE_OPENCL_LIBS})
set_target_properties(gpu_server PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${BRIDGE_BUILD_DIR}")

# ---- target 3: host kernel profiler ---------------------------------------
add_executable(bench_gpu "${CMAKE_CURRENT_SOURCE_DIR}/bench_gpu.c")
target_include_directories(bench_gpu PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(bench_gpu PRIVATE ${BRIDGE_OPENCL_LIBS})
set_target_properties(bench_gpu PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${BRIDGE_BUILD_DIR}")

# ---- ARM64 smoke test -----------------------------------------------------
add_custom_command(
  OUTPUT "${SMOKE_BIN}"
  COMMAND ${AARCH64_GCC} -std=c11 -O2 ${CROSS_FLAGS}
          ${CMAKE_CURRENT_SOURCE_DIR}/smoke/smoke.c
          -L${BRIDGE_BUILD_DIR} -l:libOpenCL.so.1
          -o ${SMOKE_BIN}
  DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/smoke/smoke.c"
          "${CMAKE_CURRENT_SOURCE_DIR}/protocol.h"
  COMMENT "Cross-building ARM64 smoke test"
  VERBATIM)
add_custom_target(smoke_test_arm ALL DEPENDS "${SMOKE_BIN}")
add_dependencies(smoke_test_arm opencl_arm_shim)

# Convenience target: print where everything landed.
# ---- target 3b: on-board Mali kernel profiler (aarch64) --------------------
# Cross-compiled with the ARM64 gcc.  The linker uses the libOpenCL.so.1 staged
# from the board in MALI_SYSROOT (NOT the x86 host ICD and NOT the RPC shim),
# so the resulting binary is a plain OpenCL client running natively on RK3588.
set(MALI_INCLUDE_FLAGS "")
set(MALI_LINK_FLAGS "")
if(MALI_SYSROOT)
  list(APPEND MALI_INCLUDE_FLAGS "-I${MALI_SYSROOT}/usr/include")
  list(APPEND MALI_LINK_FLAGS
       "-L${MALI_SYSROOT}/usr/lib/aarch64-linux-gnu"
       "-Wl,-rpath-link,${MALI_SYSROOT}/usr/lib/aarch64-linux-gnu")
endif()
add_custom_command(
  OUTPUT "${MALI_BENCH_BIN}"
  COMMAND ${AARCH64_GCC} -std=c11 -O2 -Wall -Wextra ${CROSS_FLAGS}
          ${MALI_INCLUDE_FLAGS}
          ${CMAKE_CURRENT_SOURCE_DIR}/bench_mali.c
          ${MALI_LINK_FLAGS} -l:libOpenCL.so.1 -ldl -pthread -lm
          -o ${MALI_BENCH_BIN}
  DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/bench_mali.c"
  COMMENT "Cross-building ARM64 bench_mali (guest libOpenCL from ${MALI_SYSROOT})"
  VERBATIM)
add_custom_target(bench_mali_arm ALL DEPENDS "${MALI_BENCH_BIN}")

# Convenience target: print where everything landed.
add_custom_target(bridge_info ALL
  COMMAND ${CMAKE_COMMAND} -E echo
          "shim=${SHIM_SO} server=${SERVER_BIN} bench=${BENCH_BIN} smoke=${SMOKE_BIN} mali_bench=${MALI_BENCH_BIN}")
