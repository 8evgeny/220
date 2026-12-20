cmake_minimum_required(VERSION 3.21)

project(UDP_Proxy LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Core Network)

add_executable(UDP_Proxy
    src/main.cpp
    src/raw_video_config.cpp
    src/raw_video_config.h
    src/udp_packet_router.cpp
    src/udp_packet_router.h
)

target_link_libraries(UDP_Proxy PRIVATE
    Qt6::Core
    Qt6::Network
)

configure_file(config.ini "${CMAKE_CURRENT_BINARY_DIR}/config.ini" COPYONLY)
