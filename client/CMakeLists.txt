cmake_minimum_required(VERSION 3.19)
project(VehiclePanel LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Network LinguistTools)

qt_standard_project_setup()

qt_add_executable(VehiclePanel
    WIN32 MACOSX_BUNDLE
    app/main.cpp
    ui/mainwindow.cpp
    ui/mainwindow.h
    network/device_connection.cpp
    network/device_connection.h
    protocol/protocol_parser.cpp
    protocol/protocol_parser.h
    ui/mainwindow.ui
)

qt_add_translations(
    TARGETS VehiclePanel
    TS_FILES translations/VehiclePanel_zh_CN.ts
)

target_include_directories(VehiclePanel PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

target_link_libraries(VehiclePanel
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::Network
)

install(TARGETS VehiclePanel
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET VehiclePanel
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
