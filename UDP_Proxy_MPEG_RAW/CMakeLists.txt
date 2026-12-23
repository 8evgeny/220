cmake_minimum_required(VERSION 3.21)

project(UDP_Proxy LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

option(newProtokol "Enable the new UDP command protocol" ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Core Network)
find_package(PkgConfig REQUIRED)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
    libavcodec
    libavformat
    libavutil
    libavfilter
    libswscale
)

add_executable(UDP_Proxy
    src/main.cpp
    src/raw_video_config.cpp
    src/raw_video_config.h
    src/raw_video_sender.cpp
    src/raw_video_sender.h
    src/raw_video_generator.cpp
    src/raw_video_generator.h
    src/rtp_mpegts_receiver.cpp
    src/rtp_mpegts_receiver.h
    src/udp_packet_router.cpp
    src/udp_packet_router.h
)

target_link_libraries(UDP_Proxy PRIVATE
    Qt6::Core
    Qt6::Network
    PkgConfig::FFMPEG
)

if(newProtokol)
    target_compile_definitions(UDP_Proxy PRIVATE NEW_PROTOCOL_ENABLED)
endif()

configure_file(config.ini "${CMAKE_CURRENT_BINARY_DIR}/config.ini" COPYONLY)
