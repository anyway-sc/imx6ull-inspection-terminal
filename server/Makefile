CC = arm-linux-gnueabihf-gcc
CFLAGS ?= -std=gnu99 -Wall -Wextra -Wpedantic -O0 -g
LDLIBS ?= -lrt
TARGET = tcp_ping_server
SOURCES = app/tcp_ping_server.c network/client_session.c protocol/command_protocol.c business/command_dispatch.c network/tcp_output.c peripherals/sensors/devices/ap3216c.c peripherals/sensors/devices/icm20608.c peripherals/sensors/devices/dht11.c peripherals/sensors/devices/sr04.c peripherals/sensors/devices/sr501.c peripherals/sensors/sensor_sampler.c peripherals/camera/camera_worker.c ipc/ipc_protocol.c ipc/process_manager.c
CAMERA_TARGET = $(dir $(TARGET))camera_service
CAMERA_SOURCES = peripherals/camera/camera_service.c peripherals/camera/camera_capture.c ipc/ipc_protocol.c ipc/process_manager.c
HEADERS = $(wildcard network/*.h protocol/*.h business/*.h peripherals/camera/*.h peripherals/sensors/*.h peripherals/sensors/devices/*.h ipc/*.h common/*.h)

.PHONY: all clean

all: $(TARGET) $(CAMERA_TARGET)

$(TARGET): $(SOURCES) $(HEADERS)
	$(CC) -I. $(CPPFLAGS) $(CFLAGS) -pthread $(SOURCES) $(LDFLAGS) $(LDLIBS) -o $@

$(CAMERA_TARGET): $(CAMERA_SOURCES) $(HEADERS)
	$(CC) -I. $(CPPFLAGS) $(CFLAGS) $(CAMERA_SOURCES) $(LDFLAGS) $(LDLIBS) -o $@

clean:
	rm -f $(TARGET) $(CAMERA_TARGET)
