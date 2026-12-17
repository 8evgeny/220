cmake_minimum_required(VERSION 3.21)

project(GoenTerminal_new_Protocol VERSION 1.0 LANGUAGES CXX)

include(CTest)

set(VLX_STREAM_TYPE "RTP" CACHE STRING "VLX transport for MPEG-TS streams")
set_property(CACHE VLX_STREAM_TYPE PROPERTY STRINGS RTP SRT)
string(TOUPPER "${VLX_STREAM_TYPE}" VLX_STREAM_TYPE_NORMALIZED)

if(VLX_STREAM_TYPE_NORMALIZED STREQUAL "RTP")
    set(VLX_STREAM_TYPE_DEFINITION VLX_STREAM_TYPE_RTP_MPEG_TS)
elseif(VLX_STREAM_TYPE_NORMALIZED STREQUAL "SRT")
    set(VLX_STREAM_TYPE_DEFINITION VLX_STREAM_TYPE_SRT_MPEG_TS)
else()
    message(FATAL_ERROR "VLX_STREAM_TYPE must be RTP or SRT (got '${VLX_STREAM_TYPE}').")
endif()

message(STATUS "VLX MPEG-TS transport: ${VLX_STREAM_TYPE_NORMALIZED}")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Core Gui Widgets Network SerialPort)
find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs highgui videoio)
find_package(OpenMP REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
    libavcodec
    libavformat
    libavutil
    libswscale
    libswresample
)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)

set(TERMINAL_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")

file(GLOB_RECURSE TERMINAL_SOURCES CONFIGURE_DEPENDS
    "${TERMINAL_ROOT}/src/*.cpp"
    "${TERMINAL_ROOT}/modules/eth/eth/*.cpp"
)
list(FILTER TERMINAL_SOURCES EXCLUDE REGEX "/pcap[^/]*\\.cpp$")

set(VLX_STREAM_SOURCES
    "${TERMINAL_ROOT}/src/mainwindow.cpp"
    "${TERMINAL_ROOT}/src/device_parts/vlx/vlx_stream_channel.cpp"
    "${TERMINAL_ROOT}/src/device_parts/vlx/vlx_telemetry_channel.cpp"
)
set_source_files_properties(${VLX_STREAM_SOURCES} PROPERTIES
    COMPILE_DEFINITIONS "${VLX_STREAM_TYPE_DEFINITION}"
)

set(QMV_SOURCES
    modules/QMV/qmv/qmvmodel.cpp
    modules/QMV/qmv/qmvview.cpp
    modules/QMV/qmv/property/property.cpp
    modules/QMV/qmv/property/valueproperty.cpp
    modules/QMV/qmv/property/intvalueproperty.cpp
    modules/QMV/qmv/property/doublevalueproperty.cpp
    modules/QMV/qmv/property/booleanvalueproperty.cpp
    modules/QMV/qmv/property/stringvalueproperty.cpp
    modules/QMV/qmv/property/cmdproperty.cpp
    modules/QMV/qmv/property/comboboxproperty.cpp
    modules/QMV/qmv/property/textvalueproperty.cpp
    modules/QMV/qmv/widget/keyfilter.cpp
    modules/QMV/qmv/widget/enterkeyfilter.cpp
    modules/QMV/qmv/widget/inoutwidget.cpp
    modules/QMV/qmv/widget/setgetwidget.cpp
    modules/QMV/qmv/widget/inoutcheckboxwidget.cpp
    modules/QMV/qmv/widget/inoutcomboboxwidget.cpp
    modules/QMV/qmv/widget/inoutcmdwidget.cpp
    modules/QMV/qmv/widget/inoutsliderwidget.cpp
    modules/QMV/qmv/widget/outplaintextwidget.cpp
    modules/QMV/qmv/widget/inoutuintwidget.cpp
    modules/QMV/qmv/widget/inoutintwidget.cpp
    modules/QMV/qmv/widget/inoutufloatwidget.cpp
    modules/QMV/qmv/widget/inoutfloatwidget.cpp
    modules/QMV/qmv/widget/inoutbinwidget.cpp
    modules/QMV/qmv/widget/inoutstringwidget.cpp
    modules/QMV/qmv/widget/inouthexwidget.cpp
    modules/QMV/qmv/widget/waitinggifmoviesingleton.cpp
    modules/QMV/qmv/tools/accessor.cpp
    modules/QMV/qmv/tools/help.cpp
    modules/QMV/qmv/tools/about.cpp
)

file(GLOB_RECURSE TERMINAL_HEADERS CONFIGURE_DEPENDS
    "${TERMINAL_ROOT}/src/*.h"
    "${TERMINAL_ROOT}/src/*.hpp"
    "${TERMINAL_ROOT}/modules/eth/eth/*.h"
)
list(FILTER TERMINAL_HEADERS EXCLUDE REGEX "/pcap[^/]*\\.h$")

set(QMV_HEADERS)
foreach(QMV_SOURCE IN LISTS QMV_SOURCES)
    get_filename_component(QMV_SOURCE_DIR "${QMV_SOURCE}" DIRECTORY)
    get_filename_component(QMV_SOURCE_NAME "${QMV_SOURCE}" NAME_WE)
    set(QMV_HEADER "${TERMINAL_ROOT}/${QMV_SOURCE_DIR}/${QMV_SOURCE_NAME}.h")
    if(EXISTS "${QMV_HEADER}")
        list(APPEND QMV_HEADERS "${QMV_HEADER}")
    endif()
endforeach()

file(GLOB_RECURSE TERMINAL_FORMS CONFIGURE_DEPENDS
    "${TERMINAL_ROOT}/src/*.ui"
    "${TERMINAL_ROOT}/modules/QMV/qmv/*.ui"
)

set(CMAKE_AUTOUIC_SEARCH_PATHS
    "${TERMINAL_ROOT}/src"
    "${TERMINAL_ROOT}/modules/QMV"
)

add_executable(GoenTerminalV
    ${TERMINAL_SOURCES}
    ${TERMINAL_HEADERS}
    ${TERMINAL_FORMS}
    ${QMV_SOURCES}
    ${QMV_HEADERS}
    resource/goenterminal_resources.qrc
    modules/QMV/qmv_resources.qrc
)

target_include_directories(GoenTerminalV PRIVATE
    "${TERMINAL_ROOT}/src"
    "${TERMINAL_ROOT}/src/vlx_common"
    "${TERMINAL_ROOT}/modules/QMV"
    "${TERMINAL_ROOT}/modules/eth"
    "${TERMINAL_ROOT}/external_libs/ETLD/include"
    ${OpenCV_INCLUDE_DIRS}
)

target_compile_definitions(GoenTerminalV PRIVATE
    QT_DEPRECATED_WARNINGS
    SUBJECT_PROJECT
    OMP_EN=1
    OMP_THR=8
    OPENCV4
    FFMPEG
)

if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    set(ETLD_PLATFORM win32)
elseif(WIN32)
    set(ETLD_PLATFORM win64)
else()
    set(ETLD_PLATFORM unix64)
endif()

set(ETLD_RELEASE_LIBRARY "${TERMINAL_ROOT}/external_libs/ETLD/lib/${ETLD_PLATFORM}/libETLD.a")
set(ETLD_DEBUG_LIBRARY "${TERMINAL_ROOT}/external_libs/ETLD/lib/${ETLD_PLATFORM}/libETLDd.a")
if(NOT EXISTS "${ETLD_RELEASE_LIBRARY}" OR NOT EXISTS "${ETLD_DEBUG_LIBRARY}")
    message(FATAL_ERROR "The bundled ETLD libraries for ${ETLD_PLATFORM} are missing.")
endif()

add_library(ETLD STATIC IMPORTED)
set_target_properties(ETLD PROPERTIES
    IMPORTED_CONFIGURATIONS "Debug;Release"
    IMPORTED_LOCATION_DEBUG "${ETLD_DEBUG_LIBRARY}"
    IMPORTED_LOCATION_RELEASE "${ETLD_RELEASE_LIBRARY}"
    MAP_IMPORTED_CONFIG_RELWITHDEBINFO Release
    MAP_IMPORTED_CONFIG_MINSIZEREL Release
)

target_link_libraries(GoenTerminalV PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
    Qt6::SerialPort
    ${OpenCV_LIBS}
    PkgConfig::FFMPEG
    PkgConfig::SDL2
    OpenMP::OpenMP_CXX
    ETLD
)

if(BUILD_TESTING)
    add_executable(new_udp_command_encoder_test
        tests/new_udp_command_encoder_test.cpp
        src/device_parts/cmd/cmd.cpp
        src/device_parts/cmd/packet.cpp
        src/device_parts/cmd/new_udp_command_encoder.cpp
    )
    target_include_directories(new_udp_command_encoder_test PRIVATE "${TERMINAL_ROOT}/src")
    target_link_libraries(new_udp_command_encoder_test PRIVATE Qt6::Core)
    add_test(NAME new_udp_command_encoder_test COMMAND new_udp_command_encoder_test)

    add_executable(goen_raw_video_receiver_test
        tests/goen_raw_video_receiver_test.cpp
        modules/eth/eth/goenserver.cpp
        modules/eth/eth/socket/socket.cpp
        modules/eth/eth/socket/socketaddress.cpp
        modules/eth/eth/socket/udpclient.cpp
        modules/eth/eth/socket/udpserver.cpp
        modules/eth/eth/socket/udpsocket.cpp
    )
    target_include_directories(goen_raw_video_receiver_test PRIVATE
        "${TERMINAL_ROOT}/src"
        "${TERMINAL_ROOT}/modules/eth"
        "${TERMINAL_ROOT}/modules/eth/eth"
    )
    target_link_libraries(goen_raw_video_receiver_test PRIVATE Qt6::Core Qt6::Network)
    add_test(NAME goen_raw_video_receiver_test COMMAND goen_raw_video_receiver_test)
endif()

file(READ "${TERMINAL_ROOT}/build_number.txt" BUILD_NUMBER)
string(STRIP "${BUILD_NUMBER}" BUILD_NUMBER)
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/generated/version.h"
    "#ifndef VERSION_H\n#define VERSION_H\n#define BUILD_NUMBER \"${BUILD_NUMBER}\"\n#endif\n"
)
target_include_directories(GoenTerminalV PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
