cmake_minimum_required(VERSION 3.16)
project(ldc_cli LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Core SerialPort)

add_executable(ldc_cli
    source/main.cpp
    source/crc7.cpp
    source/protocol.cpp
    source/serial_link.cpp
    source/console.cpp
)

target_include_directories(ldc_cli PRIVATE include)
target_link_libraries(ldc_cli PRIVATE Qt6::Core Qt6::SerialPort)
