#ifdef NDEBUG
#undef NDEBUG
#endif
#include "network/tcp_output.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct sink {
    unsigned char bytes[3 * TCP_OUTPUT_BURST_BYTES];
    size_t used, chunk;
    unsigned int calls, step;
    int errors[8];
};

static ptrdiff_t collect(void *opaque, const void *data, size_t length)
{
    struct sink *sink = opaque;
    ++sink->calls;
    if (sink->step < 8 && sink->errors[sink->step] != 0) {
        errno = sink->errors[sink->step++];
        return -1;
    }
    ++sink->step;
    size_t count = sink->chunk != 0 && length > sink->chunk ? sink->chunk : length;
    assert(sink->used + count <= sizeof(sink->bytes));
    memcpy(sink->bytes + sink->used, data, count);
    sink->used += count;
    return (ptrdiff_t)count;
}

static struct camera_jpeg make_image(size_t length)
{
    struct camera_jpeg image = {malloc(length), length, 640, 480};
    assert(image.data != NULL);
    memset(image.data, 'Z', length);
    image.data[0] = 0xff; image.data[1] = 0xd8;
    image.data[2] = '\n'; image.data[3] = '\0';
    image.data[length-2] = 0xff; image.data[length-1] = 0xd9;
    return image;
}

static void check_partial_and_order(void)
{
    struct tcp_output output;
    tcp_output_init(&output);
    struct camera_jpeg image = make_image(32);
    unsigned char expected[32];
    memcpy(expected, image.data, sizeof(expected));
    assert(tcp_output_enqueue_jpeg(&output, 7, &image, 100) == 0);
    assert(image.data == NULL && image.size == 0);
    assert(tcp_output_enqueue_text(&output, "PONG\n", 5, 101) == 0);
    struct sink sink = {0};
    sink.chunk = 3;
    sink.errors[1] = EINTR;
    sink.errors[3] = EAGAIN;
    assert(tcp_output_flush(&output, collect, &sink, 110) == 0);
    assert(tcp_output_has_jpeg(&output) && sink.used == 6);
    while (tcp_output_has_pending(&output))
        assert(tcp_output_flush(&output, collect, &sink, 120) == 0);
    const char header[] = "JPEG 7 32\n";
    assert(sink.used == sizeof(header)-1 + sizeof(expected) + 5);
    assert(memcmp(sink.bytes, header, sizeof(header)-1) == 0);
    assert(memcmp(sink.bytes+sizeof(header)-1, expected, sizeof(expected)) == 0);
    assert(memcmp(sink.bytes+sizeof(header)-1+sizeof(expected), "PONG\n", 5) == 0);
    assert(output.messages == 0 && output.retained_bytes == 0 && !tcp_output_has_jpeg(&output));
    tcp_output_destroy(&output);
}

static void check_deadline_and_limits(void)
{
    struct tcp_output output;
    tcp_output_init(&output);
    struct camera_jpeg image = make_image(32), second = make_image(32);
    assert(tcp_output_enqueue_jpeg(&output, 1, &image, 0) == 0);
    assert(tcp_output_enqueue_jpeg(&output, 2, &second, 0) == -1 && errno == EAGAIN);
    assert(second.data != NULL);
    free(second.data);
    struct sink sink = {0};
    sink.chunk = 1;
    sink.errors[1] = EAGAIN;
    assert(tcp_output_flush(&output, collect, &sink, 4999) == 0);
    assert(tcp_output_poll_timeout(&output, 4999, 100) == 1);
    assert(tcp_output_flush(&output, collect, &sink, 5000) == -1 && errno == ETIMEDOUT);
    assert(sink.used == 1); /* 已取得进展也不能把总期限重新计时。 */
    tcp_output_destroy(&output);
    for (unsigned int i=0; i<TCP_OUTPUT_MESSAGE_LIMIT; ++i)
        assert(tcp_output_enqueue_text(&output, "PONG\n", 5, 0) == 0);
    assert(!tcp_output_has_room(&output));
    assert(tcp_output_enqueue_text(&output, "PONG\n", 5, 0) == -1 && errno == ENOBUFS);
    tcp_output_destroy(&output);
    assert(output.retained_bytes == 0 && output.messages == 0);
}

static void check_fairness_and_failure(void)
{
    struct tcp_output output;
    tcp_output_init(&output);
    struct camera_jpeg image = make_image(2 * TCP_OUTPUT_BURST_BYTES);
    assert(tcp_output_enqueue_jpeg(&output, 4, &image, 0) == 0);
    struct sink sink = {0};
    assert(tcp_output_flush(&output, collect, &sink, 1) == 0);
    assert(sink.used == TCP_OUTPUT_BURST_BYTES && tcp_output_has_pending(&output));
    assert(sink.calls <= TCP_OUTPUT_BURST_CALLS);
    tcp_output_destroy(&output);
    memset(&sink, 0, sizeof(sink));
    sink.chunk = 1;
    assert(tcp_output_enqueue_text(&output, "123456789012345678901234567890\n", 31, 0) == 0);
    assert(tcp_output_flush(&output, collect, &sink, 1) == 0);
    assert(sink.calls == TCP_OUTPUT_BURST_CALLS && tcp_output_has_pending(&output));
    sink.errors[0] = EPIPE; sink.step = 0;
    assert(tcp_output_flush(&output, collect, &sink, 2) == -1 && errno == EPIPE);
    tcp_output_destroy(&output);
}

int main(void)
{
    check_partial_and_order();
    check_deadline_and_limits();
    check_fairness_and_failure();
    puts("通过：短写续传、EINTR/EAGAIN、图片与文本边界、总期限、有界队列和每轮发送预算");
    return 0;
}
