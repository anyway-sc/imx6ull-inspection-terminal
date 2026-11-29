set(CLIENT "${PROJECT_SOURCE_DIR}/client")
set(SERVER "${PROJECT_SOURCE_DIR}/server")

if(VEHICLE_BUILD_QT_TESTS)
add_library(VehiclePanelWindow STATIC "${CLIENT}/ui/mainwindow.cpp" "${CLIENT}/ui/mainwindow.h"
    "${CLIENT}/network/device_connection.cpp" "${CLIENT}/network/device_connection.h"
    "${CLIENT}/protocol/protocol_parser.cpp" "${CLIENT}/protocol/protocol_parser.h")
target_include_directories(VehiclePanelWindow PUBLIC "${CLIENT}")
target_link_libraries(VehiclePanelWindow PUBLIC Qt::Core Qt::Widgets Qt::Network)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(VehiclePanelWindow PRIVATE -Wall -Wextra -Wpedantic)
endif()

function(add_window_check target source)
    qt_add_executable(${target} ${source})
    target_link_libraries(${target} PRIVATE VehiclePanelWindow)
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
endfunction()

add_window_check(SentinelCheck client/sentinel_check.cpp)
add_window_check(Sr04Check client/sr04_check.cpp)
add_window_check(Dht11Check client/dht11_check.cpp)
add_window_check(ImuCheck client/imu_check.cpp)
add_window_check(PageCheck client/page_check.cpp)
add_window_check(PreviewCheck client/preview_check.cpp)
qt_add_executable(ProtocolParserCheck client/protocol_parser_check.cpp)
target_link_libraries(ProtocolParserCheck PRIVATE VehiclePanelWindow)
add_test(NAME ProtocolParserCheck COMMAND ProtocolParserCheck)
set_tests_properties(ProtocolParserCheck PROPERTIES TIMEOUT 15)
endif()

add_executable(TcpOutputCheck server/tcp_output_check.c "${SERVER}/network/tcp_output.c")
target_include_directories(TcpOutputCheck PRIVATE "${SERVER}" "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(TcpOutputCheck PRIVATE -Wall -Wextra -Wpedantic -Werror)
add_test(NAME TcpOutputCheck COMMAND TcpOutputCheck)

add_executable(CommandProtocolCheck server/command_protocol_check.c "${SERVER}/protocol/command_protocol.c")
target_include_directories(CommandProtocolCheck PRIVATE "${SERVER}" "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(CommandProtocolCheck PRIVATE -Wall -Wextra -Wpedantic -Werror)
add_test(NAME CommandProtocolCheck COMMAND CommandProtocolCheck)

foreach(sensor sr501 sr04)
    add_executable(${sensor}ReadCheck server/${sensor}_read_check.c "${SERVER}/peripherals/sensors/devices/${sensor}.c")
    target_include_directories(${sensor}ReadCheck PRIVATE "${SERVER}" "${CMAKE_CURRENT_SOURCE_DIR}")
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${sensor}ReadCheck PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
    add_test(NAME ${sensor}ReadCheck COMMAND ${sensor}ReadCheck)
endforeach()

add_executable(Dht11FrameCheck server/frame_check.c)
add_executable(Sr04CaptureCheck server/capture_check.c)
target_include_directories(Dht11FrameCheck PRIVATE "${PROJECT_SOURCE_DIR}")
target_include_directories(Sr04CaptureCheck PRIVATE "${PROJECT_SOURCE_DIR}")
add_test(NAME Dht11FrameCheck COMMAND Dht11FrameCheck)
add_test(NAME Sr04CaptureCheck COMMAND Sr04CaptureCheck)

find_package(Threads REQUIRED)
add_executable(ServerThreadCheck server/thread_check.c mocks/fake_devices.c
    "${SERVER}/peripherals/sensors/sensor_sampler.c")
target_include_directories(ServerThreadCheck PRIVATE "${SERVER}" "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(ServerThreadCheck PRIVATE Threads::Threads)
target_compile_options(ServerThreadCheck PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_options(ServerThreadCheck PRIVATE -Wl,--wrap=pthread_create)
if(MINGW)
    target_compile_definitions(ServerThreadCheck PRIVATE WINPTHREAD_STATIC)
    target_link_options(ServerThreadCheck PRIVATE -static)
endif()
add_test(NAME ServerThreadCheck COMMAND ServerThreadCheck)
set_tests_properties(ServerThreadCheck PROPERTIES TIMEOUT 30)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
    add_executable(MockTcpServer "${SERVER}/app/tcp_ping_server.c"
        "${SERVER}/network/client_session.c" "${SERVER}/protocol/command_protocol.c" "${SERVER}/business/command_dispatch.c"
        "${SERVER}/network/tcp_output.c"
        "${SERVER}/peripherals/sensors/sensor_sampler.c" "${SERVER}/peripherals/camera/camera_worker.c"
        "${SERVER}/ipc/ipc_protocol.c" "${SERVER}/ipc/process_manager.c" mocks/fake_devices.c)
    target_include_directories(MockTcpServer PRIVATE "${SERVER}" "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(MockTcpServer PRIVATE Threads::Threads rt)
    target_compile_options(MockTcpServer PRIVATE -Wall -Wextra -Wpedantic -Werror)
    add_executable(MockCameraService "${SERVER}/peripherals/camera/camera_service.c"
        "${SERVER}/ipc/ipc_protocol.c" "${SERVER}/ipc/process_manager.c" mocks/fake_devices.c)
    target_include_directories(MockCameraService PRIVATE "${SERVER}" "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(MockCameraService PRIVATE Threads::Threads rt)
    target_compile_options(MockCameraService PRIVATE -Wall -Wextra -Wpedantic -Werror)
    add_dependencies(MockTcpServer MockCameraService)
    add_executable(ProcessPipeCheck server/process_pipe_check.c
        "${SERVER}/ipc/process_manager.c" "${SERVER}/ipc/ipc_protocol.c")
    target_include_directories(ProcessPipeCheck PRIVATE "${SERVER}" "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(ProcessPipeCheck PRIVATE rt)
    target_compile_options(ProcessPipeCheck PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
    target_link_options(ProcessPipeCheck PRIVATE -Wl,--wrap=pipe2)
    add_dependencies(ProcessPipeCheck MockCameraService)
    add_test(NAME ProcessPipeCheck COMMAND ProcessPipeCheck "$<TARGET_FILE:MockCameraService>")
    set_tests_properties(ProcessPipeCheck PROPERTIES TIMEOUT 15)
    add_test(NAME ServerNetworkCheck COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/server/server_network_check.py" "$<TARGET_FILE:MockTcpServer>"
        "$<TARGET_FILE:MockCameraService>")
    set_tests_properties(ServerNetworkCheck PROPERTIES TIMEOUT 60 RUN_SERIAL TRUE)
    add_test(NAME ServerProcessCheck COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/server/server_process_check.py" "$<TARGET_FILE:MockTcpServer>"
        "$<TARGET_FILE:MockCameraService>")
    set_tests_properties(ServerProcessCheck PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
endif()
