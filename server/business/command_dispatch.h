#ifndef VEHICLE_COMMAND_DISPATCH_H
#define VEHICLE_COMMAND_DISPATCH_H

#include <stddef.h>

struct sensor_sampler;
struct camera_worker;
struct camera_reply;
struct tcp_output;

/* 仅由网络主线程使用，借用会话拥有的对象。 */
struct command_dispatch {
    struct sensor_sampler *sampler;
    struct camera_worker *camera;
    struct tcp_output *output;
};

/* 与 command_line_handler 签名一致；只读缓存/提交任务/排队回复，不读写 socket。 */
int command_dispatch_line(void *context, const char *line, size_t length);
/* JPEG 成功入队时移交所有权；调用者在成功或失败后均须 release reply。 */
int command_dispatch_camera_reply(struct command_dispatch *dispatch, struct camera_reply *reply);

#endif
