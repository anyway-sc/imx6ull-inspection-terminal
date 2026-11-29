set(CLIENT "${PROJECT_SOURCE_DIR}/client")
set(SERVER "${PROJECT_SOURCE_DIR}/server")

if(VEHICLE_BUILD_QT_TESTS)
add_library(VehiclePanelWindow STATIC "${CLIENT}/mainwindow.cpp" "${CLIENT}/mainwindow.h"
    "${CLIENT}/device_connection.cpp" "${CLIENT}/device_connection.h"
    "${CLIENT}/protocol_parser.cpp" "${CLIENT}/protocol_parser.h")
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

add_window_check(SentinelCheck sentinel_check.cpp)
add_window_check(Sr04Check sr04_check.cpp)
add_window_check(Dht11Check dht11_check.cpp)
add_window_check(ImuCheck imu_check.cpp)
add_window_check(PageCheck page_check.cpp)
add_window_check(PreviewCheck preview_check.cpp)
qt_add_executable(ProtocolParserCheck protocol_parser_check.cpp)
target_link_libraries(ProtocolParserCheck PRIVATE VehiclePanelWindow)
add_test(NAME ProtocolParserCheck COMMAND ProtocolParserCheck)
set_tests_properties(ProtocolParserCheck PROPERTIES TIMEOUT 15)
endif()

add_executable(TcpOutputCheck tcp_output_check.c "${SERVER}/tcp_output.c")
target_include_directories(TcpOutputCheck PRIVATE "${SERVER}")
target_compile_options(TcpOutputCheck PRIVATE -Wall -Wextra -Wpedantic -Werror)
add_test(NAME TcpOutputCheck COMMAND TcpOutputCheck)

add_executable(CommandProtocolCheck command_protocol_check.c "${SERVER}/command_protocol.c")
target_include_directories(CommandProtocolCheck PRIVATE "${SERVER}")
target_compile_options(CommandProtocolCheck PRIVATE -Wall -Wextra -Wpedantic -Werror)
add_test(NAME CommandProtocolCheck COMMAND CommandProtocolCheck)

foreach(sensor sr501 sr04)
    add_executable(${sensor}ReadCheck ${sensor}_read_check.c "${SERVER}/${sensor}.c")
    target_include_directories(${sensor}ReadCheck PRIVATE "${SERVER}")
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${sensor}ReadCheck PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
    add_test(NAME ${sensor}ReadCheck COMMAND ${sensor}ReadCheck)
endforeach()

add_executable(Dht11FrameCheck frame_check.c)
add_executable(Sr04CaptureCheck capture_check.c)
add_test(NAME Dht11FrameCheck COMMAND Dht11FrameCheck)
add_test(NAME Sr04CaptureCheck COMMAND Sr04CaptureCheck)

find_package(Threads REQUIRED)
add_executable(ServerThreadCheck thread_check.c fake_devices.c
    "${SERVER}/sensor_sampler.c")
target_include_directories(ServerThreadCheck PRIVATE "${SERVER}")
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
    add_executable(MockTcpServer "${SERVER}/tcp_ping_server.c"
        "${SERVER}/client_session.c" "${SERVER}/command_protocol.c" "${SERVER}/command_dispatch.c"
        "${SERVER}/tcp_output.c"
        "${SERVER}/sensor_sampler.c" "${SERVER}/camera_worker.c"
        "${SERVER}/ipc_protocol.c" "${SERVER}/process_manager.c" fake_devices.c)
    target_include_directories(MockTcpServer PRIVATE "${SERVER}")
    target_link_libraries(MockTcpServer PRIVATE Threads::Threads rt)
    target_compile_options(MockTcpServer PRIVATE -Wall -Wextra -Wpedantic -Werror)
    add_executable(MockCameraService "${SERVER}/camera_service.c"
        "${SERVER}/ipc_protocol.c" "${SERVER}/process_manager.c" fake_devices.c)
    target_include_directories(MockCameraService PRIVATE "${SERVER}")
    target_link_libraries(MockCameraService PRIVATE Threads::Threads rt)
    target_compile_options(MockCameraService PRIVATE -Wall -Wextra -Wpedantic -Werror)
    add_dependencies(MockTcpServer MockCameraService)
    add_executable(ProcessPipeCheck process_pipe_check.c
        "${SERVER}/process_manager.c" "${SERVER}/ipc_protocol.c")
    target_include_directories(ProcessPipeCheck PRIVATE "${SERVER}")
    target_link_libraries(ProcessPipeCheck PRIVATE rt)
    target_compile_options(ProcessPipeCheck PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
    target_link_options(ProcessPipeCheck PRIVATE -Wl,--wrap=pipe2)
    add_dependencies(ProcessPipeCheck MockCameraService)
    add_test(NAME ProcessPipeCheck COMMAND ProcessPipeCheck "$<TARGET_FILE:MockCameraService>")
    set_tests_properties(ProcessPipeCheck PROPERTIES TIMEOUT 15)
    add_test(NAME ServerNetworkCheck COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/server_network_check.py" "$<TARGET_FILE:MockTcpServer>"
        "$<TARGET_FILE:MockCameraService>")
    set_tests_properties(ServerNetworkCheck PROPERTIES TIMEOUT 60 RUN_SERIAL TRUE)
    add_test(NAME ServerProcessCheck COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/server_process_check.py" "$<TARGET_FILE:MockTcpServer>"
        "$<TARGET_FILE:MockCameraService>")
    set_tests_properties(ServerProcessCheck PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
endif()
