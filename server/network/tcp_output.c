#include "network/tcp_output.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct tcp_output_message {
    struct tcp_output_message *next;
    char text[TCP_OUTPUT_TEXT_LIMIT];
    size_t text_length, offset;
    struct camera_jpeg image;
    int64_t deadline;
};

void tcp_output_init(struct tcp_output *output)
{
    memset(output, 0, sizeof(*output));
}

static void release_head(struct tcp_output *output)
{
    struct tcp_output_message *message = output->head;
    output->head = message->next;
    if (output->head == NULL) output->tail = NULL;
    --output->messages;
    output->retained_bytes -= message->text_length + message->image.size;
    if (message->image.data != NULL) --output->jpeg_pending;
    free(message->image.data);
    free(message);
}

void tcp_output_destroy(struct tcp_output *output)
{
    while (output->head != NULL) release_head(output);
}

int tcp_output_has_pending(const struct tcp_output *output)
{
    return output->head != NULL;
}

int tcp_output_has_jpeg(const struct tcp_output *output)
{
    return output->jpeg_pending != 0;
}

int tcp_output_has_room(const struct tcp_output *output)
{
    return output->messages < TCP_OUTPUT_MESSAGE_LIMIT;
}

static struct tcp_output_message *make_message(struct tcp_output *output,
                                               size_t text_length, size_t image_length,
                                               int64_t now)
{
    if (now < 0 || now > INT64_MAX - TCP_OUTPUT_TIMEOUT_MS || text_length == 0 ||
        text_length > TCP_OUTPUT_TEXT_LIMIT || image_length > CAMERA_MAX_JPEG_BYTES) {
        errno = EINVAL;
        return NULL;
    }
    if (!tcp_output_has_room(output) ||
        text_length + image_length > TCP_OUTPUT_BYTE_LIMIT - output->retained_bytes) {
        errno = ENOBUFS;
        return NULL;
    }
    struct tcp_output_message *message = calloc(1, sizeof(*message));
    if (message == NULL) return NULL;
    message->text_length = text_length;
    /* 从入队起计时，短写或可写事件均不延长期限。 */
    message->deadline = now + TCP_OUTPUT_TIMEOUT_MS;
    return message;
}

static void append_message(struct tcp_output *output, struct tcp_output_message *message)
{
    if (output->tail == NULL) output->head = message;
    else output->tail->next = message;
    output->tail = message;
    ++output->messages;
    output->retained_bytes += message->text_length + message->image.size;
    if (message->image.data != NULL) ++output->jpeg_pending;
}

int tcp_output_enqueue_text(struct tcp_output *output, const char *text, size_t length, int64_t now)
{
    if (text == NULL) { errno = EINVAL; return -1; }
    struct tcp_output_message *message = make_message(output, length, 0, now);
    if (message == NULL) return -1;
    memcpy(message->text, text, length);
    append_message(output, message);
    return 0;
}

int tcp_output_enqueue_jpeg(struct tcp_output *output, unsigned int id,
                            struct camera_jpeg *image, int64_t now)
{
    if (id == 0 || image == NULL || image->data == NULL || image->size < 4 ||
        image->size > CAMERA_MAX_JPEG_BYTES) { errno = EINVAL; return -1; }
    if (tcp_output_has_jpeg(output)) { errno = EAGAIN; return -1; }
    char header[TCP_OUTPUT_TEXT_LIMIT];
    const int length = snprintf(header, sizeof(header), "JPEG %u %zu\n", id, image->size);
    if (length < 0 || (size_t)length >= sizeof(header)) { errno = EINVAL; return -1; }
    struct tcp_output_message *message = make_message(output, (size_t)length, image->size, now);
    if (message == NULL) return -1;
    memcpy(message->text, header, (size_t)length);
    message->image = *image;
    memset(image, 0, sizeof(*image));
    append_message(output, message);
    return 0;
}

int tcp_output_poll_timeout(const struct tcp_output *output, int64_t now, int maximum_ms)
{
    if (now < 0 || maximum_ms < 0) { errno = EINVAL; return -1; }
    if (output->head == NULL) return maximum_ms;
    if (now >= output->head->deadline) { errno = ETIMEDOUT; return -1; }
    const int64_t remaining = output->head->deadline - now;
    return remaining < maximum_ms ? (int)remaining : maximum_ms;
}

int tcp_output_flush(struct tcp_output *output, tcp_output_write writer, void *context, int64_t now)
{
    if (writer == NULL) { errno = EINVAL; return -1; }
    if (tcp_output_poll_timeout(output, now, 0) < 0) return -1;
    size_t budget = TCP_OUTPUT_BURST_BYTES;
    for (unsigned int calls = 0; output->head != NULL && budget > 0 &&
         calls < TCP_OUTPUT_BURST_CALLS; ++calls) {
        struct tcp_output_message *message = output->head;
        if (now >= message->deadline) { errno = ETIMEDOUT; return -1; }
        const int in_header = message->offset < message->text_length;
        const void *data = in_header ? (const void *)(message->text + message->offset)
            : (const void *)(message->image.data + message->offset - message->text_length);
        size_t remaining = in_header ? message->text_length - message->offset
            : message->text_length + message->image.size - message->offset;
        if (remaining > budget) remaining = budget;
        const ptrdiff_t written = writer(context, data, remaining);
        if (written > 0) {
            if ((size_t)written > remaining) { errno = EIO; return -1; }
            message->offset += (size_t)written;
            budget -= (size_t)written;
            if (message->offset == message->text_length + message->image.size)
                release_head(output);
            continue;
        }
        if (written < 0 && errno == EINTR) continue;
        if (written < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return 0;
        if (written == 0) errno = EPIPE;
        return -1;
    }
    return 0;
}
