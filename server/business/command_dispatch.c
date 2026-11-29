#include "business/command_dispatch.h"
#include "protocol/command_protocol.h"
#include "peripherals/camera/camera_worker.h"
#include "ipc/process_manager.h"
#include "peripherals/sensors/sensor_sampler.h"
#include "network/tcp_output.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>

static int queue_text(struct command_dispatch *dispatch, const char *text, size_t length)
{
    const int64_t now = process_monotonic_ms();
    return now < 0 ? -1 : tcp_output_enqueue_text(dispatch->output, text, length, now);
}

int command_dispatch_camera_reply(struct command_dispatch *dispatch, struct camera_reply *reply)
{
    const int64_t now = process_monotonic_ms();
    if (now < 0) return -1;
    if (reply->image.data != NULL)
        return tcp_output_enqueue_jpeg(dispatch->output, reply->id, &reply->image, now);
    char header[128];
    const int length = snprintf(header, sizeof(header), "%s %u %s\n",
                                reply->status, reply->id, reply->detail);
    if (length < 0 || (size_t)length >= sizeof(header)) return -1;
    return tcp_output_enqueue_text(dispatch->output, header, (size_t)length, now);
}

static int queue_sensor_reply(struct command_dispatch *dispatch, enum sensor_kind kind,
                              unsigned int id)
{
    static const char *const names[SENSOR_COUNT] = {
        "AP3216C", "ICM20608", "DHT11", "SR04", "SR501"
    };
    struct sensor_snapshot snapshot;
    char reply[256];
    int length;
    if (sensor_sampler_get(dispatch->sampler, kind, &snapshot) < 0) {
        length = snprintf(reply, sizeof(reply), "ERR %u %s_READ\n", id, names[kind]);
    } else {
        const union sensor_value *value = &snapshot.value;
        switch (kind) {
        case SENSOR_AP3216C:
            length = snprintf(reply, sizeof(reply), "AP3216C %u %ld %ld %ld\n", id,
                              value->ap3216c.ir, value->ap3216c.als, value->ap3216c.ps);
            break;
        case SENSOR_ICM20608:
            length = snprintf(reply, sizeof(reply),
                "ICM20608 %u %" PRId32 " %" PRId32 " %" PRId32 " %" PRId32
                " %" PRId32 " %" PRId32 " %" PRId32 "\n", id,
                value->icm20608.gx, value->icm20608.gy, value->icm20608.gz,
                value->icm20608.ax, value->icm20608.ay, value->icm20608.az, value->icm20608.temp);
            break;
        case SENSOR_DHT11:
            length = snprintf(reply, sizeof(reply), "DHT11 %u %u %u\n", id,
                              value->dht11.humidity_tenths, value->dht11.temperature_tenths);
            break;
        case SENSOR_SR04:
            length = snprintf(reply, sizeof(reply), "SR04 %u %u %u\n", id,
                              value->sr04.distance_mm, value->sr04.pulse_us);
            break;
        case SENSOR_SR501:
            length = snprintf(reply, sizeof(reply), "SR501 %u %u\n", id, value->sr501);
            break;
        default: return -1;
        }
    }
    if (length < 0 || (size_t)length >= sizeof(reply)) return -1;
    return queue_text(dispatch, reply, (size_t)length);
}

static int submit_camera(struct command_dispatch *dispatch, enum camera_request_kind kind,
                         unsigned int id)
{
    const struct camera_request request = {kind, id};
    if (camera_worker_submit(dispatch->camera, request) == 0) return 0;
    struct camera_reply reply = {id, "ERR",
        errno == EAGAIN ? "CAMERA_BUSY" : "CAMERA_START", {0}};
    return command_dispatch_camera_reply(dispatch, &reply);
}

int command_dispatch_line(void *context, const char *line, size_t length)
{
    struct command_dispatch *dispatch = context;
    struct command command;
    const enum command_parse_result result = command_parse(line, length, &command);
    if (result == COMMAND_BAD_REQUEST) return queue_text(dispatch, "ERR BAD_REQUEST\n", 16);
    if (result == COMMAND_UNKNOWN) return queue_text(dispatch, "ERR UNKNOWN_COMMAND\n", 20);
    /* 显式映射，命令表的顺序不再依赖传感器或相机枚举的排列。 */
    switch (command.kind) {
    case COMMAND_PING: return queue_text(dispatch, "PONG\n", 5);
    case COMMAND_READ_AP3216C: return queue_sensor_reply(dispatch, SENSOR_AP3216C, command.id);
    case COMMAND_READ_ICM20608: return queue_sensor_reply(dispatch, SENSOR_ICM20608, command.id);
    case COMMAND_READ_DHT11: return queue_sensor_reply(dispatch, SENSOR_DHT11, command.id);
    case COMMAND_READ_SR04: return queue_sensor_reply(dispatch, SENSOR_SR04, command.id);
    case COMMAND_READ_SR501: return queue_sensor_reply(dispatch, SENSOR_SR501, command.id);
    case COMMAND_CAPTURE_JPEG: return submit_camera(dispatch, CAMERA_CAPTURE, command.id);
    case COMMAND_PREVIEW_START: return submit_camera(dispatch, CAMERA_PREVIEW_START, command.id);
    case COMMAND_PREVIEW_FRAME: return submit_camera(dispatch, CAMERA_PREVIEW_FRAME, command.id);
    case COMMAND_PREVIEW_STOP: return submit_camera(dispatch, CAMERA_PREVIEW_STOP, command.id);
    }
    errno = EINVAL;
    return -1;
}
