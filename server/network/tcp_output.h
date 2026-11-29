#ifndef VEHICLE_TCP_OUTPUT_H
#define VEHICLE_TCP_OUTPUT_H

#include "peripherals/camera/camera_capture.h"
#include <stddef.h>
#include <stdint.h>

#define TCP_OUTPUT_MESSAGE_LIMIT 32u
#define TCP_OUTPUT_TEXT_LIMIT 256u
#define TCP_OUTPUT_BYTE_LIMIT (CAMERA_MAX_JPEG_BYTES + TCP_OUTPUT_MESSAGE_LIMIT * TCP_OUTPUT_TEXT_LIMIT)
#define TCP_OUTPUT_TIMEOUT_MS 5000
#define TCP_OUTPUT_BURST_BYTES (64u * 1024u)
#define TCP_OUTPUT_BURST_CALLS 16u

struct tcp_output_message;
struct tcp_output {
    struct tcp_output_message *head, *tail;
    size_t messages, retained_bytes;
    unsigned int jpeg_pending;
};

/* 与 socket 解耦，测试可以注入短写、EAGAIN、EINTR 及连接错误。 */
typedef ptrdiff_t (*tcp_output_write)(void *context, const void *data, size_t length);

void tcp_output_init(struct tcp_output *output);
void tcp_output_destroy(struct tcp_output *output);
int tcp_output_has_pending(const struct tcp_output *output);
int tcp_output_has_jpeg(const struct tcp_output *output);
int tcp_output_has_room(const struct tcp_output *output);
int tcp_output_enqueue_text(struct tcp_output *output, const char *text, size_t length, int64_t now);
/* 成功时接管 image 并清空原结构；失败时调用者仍负责释放。 */
int tcp_output_enqueue_jpeg(struct tcp_output *output, unsigned int id,
                            struct camera_jpeg *image, int64_t now);
/* 只在 socket 可写时调用；每轮限制字节数和调用次数，EAGAIN 立即返回。 */
int tcp_output_flush(struct tcp_output *output, tcp_output_write writer, void *context, int64_t now);
/* 返回主循环的等待毫秒数；排队总期限到期时返回 -1 / ETIMEDOUT。 */
int tcp_output_poll_timeout(const struct tcp_output *output, int64_t now, int maximum_ms);

#endif
