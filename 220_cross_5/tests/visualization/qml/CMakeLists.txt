cmake_minimum_required(VERSION 3.16)

project(goen220_tracking_visualizer_qml LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Подсказка для хоста: Qt 6.10.3 (при отсутствии — 6.7.0).
# Если Qt уже найден через CMAKE_PREFIX_PATH / CMAKE_TOOLCHAIN_FILE, этот блок ничего не меняет.
if(NOT CMAKE_PREFIX_PATH)
    foreach(_qt_hint IN ITEMS "/CADs/Qt/6.10.3/gcc_64" "/CADs/Qt/6.7.0/gcc_64")
        if(EXISTS "${_qt_hint}/lib/cmake/Qt6/Qt6Config.cmake")
            list(APPEND CMAKE_PREFIX_PATH "${_qt_hint}")
            break()
        endif()
    endforeach()
endif()

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    QuickControls2
    QuickDialogs2
    QuickDialogs2QuickImpl
    QuickLayouts
)

qt_add_executable(tracking_visualizer_qml main.cpp)

qt_add_resources(tracking_visualizer_qml "qml_sources"
    PREFIX "/"
    FILES
        main.qml
        PlaneCanvas.qml
        GraphCanvas.qml
        VideoCanvas.qml
        TrackingData.js
)

target_link_libraries(tracking_visualizer_qml PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickDialogs2
    Qt6::QuickDialogs2QuickImpl
    Qt6::QuickLayouts
)
