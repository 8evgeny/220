cmake_minimum_required(VERSION 3.21)

project(UDP_Proxy LANGUAGES CXX)

include(CTest)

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

if(BUILD_TESTING)
    add_executable(raw_video_sender_test
        tests/raw_video_sender_test.cpp
        src/raw_video_sender.cpp
        src/raw_video_sender.h
        src/raw_video_config.h
    )
    target_include_directories(raw_video_sender_test PRIVATE src)
    target_link_libraries(raw_video_sender_test PRIVATE Qt6::Core Qt6::Network)
    add_test(NAME raw_video_sender_test COMMAND raw_video_sender_test)

    add_executable(udp_packet_router_test
        tests/udp_packet_router_test.cpp
        src/udp_packet_router.cpp
        src/udp_packet_router.h
    )
    target_include_directories(udp_packet_router_test PRIVATE src)
    target_link_libraries(udp_packet_router_test PRIVATE Qt6::Core Qt6::Network)
    add_test(NAME udp_packet_router_test COMMAND udp_packet_router_test)
endif()
