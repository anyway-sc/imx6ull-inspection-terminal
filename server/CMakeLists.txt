add_executable(tcp_ping_server
    app/tcp_ping_server.c
    network/client_session.c
    protocol/command_protocol.c
    business/command_dispatch.c
    network/tcp_output.c
    peripherals/sensors/devices/ap3216c.c
    peripherals/sensors/devices/icm20608.c
    peripherals/sensors/devices/dht11.c
    peripherals/sensors/devices/sr04.c
    peripherals/sensors/devices/sr501.c
    peripherals/sensors/sensor_sampler.c
    peripherals/camera/camera_worker.c
    ipc/ipc_protocol.c
    ipc/process_manager.c
)
find_package(Threads REQUIRED)
target_compile_options(tcp_ping_server PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(tcp_ping_server PRIVATE Threads::Threads rt)

add_executable(camera_service peripherals/camera/camera_service.c peripherals/camera/camera_capture.c ipc/ipc_protocol.c ipc/process_manager.c)
target_compile_options(camera_service PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(camera_service PRIVATE rt)
add_dependencies(tcp_ping_server camera_service)

target_include_directories(tcp_ping_server PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(camera_service PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
