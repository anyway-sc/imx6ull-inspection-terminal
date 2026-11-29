#define _GNU_SOURCE
#include "network/client_session.h"
#include "peripherals/camera/camera_worker.h"
#include "business/command_dispatch.h"
#include "protocol/command_protocol.h"
#include "ipc/process_manager.h"
#include "network/tcp_output.h"

#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>

struct client_session {
    int fd;
    struct command_stream input;
    struct tcp_output output;
    struct command_dispatch dispatch;
};

/* 唯一的 socket 写入口，不在这里等待。 */
static ptrdiff_t write_socket(void *context, const void *data, size_t length)
{
    const struct client_session *session = context;
    return (ptrdiff_t)send(session->fd, data, length, MSG_NOSIGNAL);
}

struct client_session *client_session_create(int fd, const char *device, struct sensor_sampler *sampler)
{
    struct client_session *session = calloc(1, sizeof(*session));
    if (session == NULL) return NULL;
    session->fd = fd;
    command_stream_init(&session->input);
    tcp_output_init(&session->output);
    session->dispatch = (struct command_dispatch){sampler, camera_worker_create(device), &session->output};
    if (session->dispatch.camera == NULL) perror("camera_worker_create");
    return session;
}

int client_session_prepare(struct client_session *session, struct pollfd *descriptors)
{
    struct camera_worker *camera = session->dispatch.camera;
    camera_worker_set_output_pending(camera, tcp_output_has_jpeg(&session->output));
    camera_worker_service(camera, 0, 0);
    struct camera_reply reply;
    if (!tcp_output_has_jpeg(&session->output) && tcp_output_has_room(&session->output) &&
        camera_worker_take(camera, &reply) == 1) {
        const int result = command_dispatch_camera_reply(&session->dispatch, &reply);
        camera_reply_release(&reply);
        if (result < 0) return -1;
    }
    camera_worker_set_output_pending(camera, tcp_output_has_jpeg(&session->output));
    const int64_t now = process_monotonic_ms();
    if (now < 0) return -1;
    const int timeout = tcp_output_poll_timeout(&session->output, now, 100);
    if (timeout < 0) return -1;
    descriptors[0] = (struct pollfd){session->fd,
        POLLIN | (tcp_output_has_pending(&session->output) ? POLLOUT : 0), 0};
    camera_worker_pollfds(camera, &descriptors[1]);
    return timeout;
}

static int receive_commands(struct client_session *session)
{
    char buffer[256];
    const ssize_t count = recv(session->fd, buffer, sizeof(buffer), 0);
    if (count < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) return 0;
    if (count == 0) return 1;
    if (count < 0) return -1;
    return command_stream_feed(&session->input, buffer, (size_t)count,
                               command_dispatch_line, &session->dispatch);
}

int client_session_handle(struct client_session *session, const struct pollfd *descriptors)
{
    camera_worker_service(session->dispatch.camera, descriptors[1].revents, descriptors[2].revents);
    const short events = descriptors[0].revents;
    if (events & (POLLIN | POLLHUP)) {
        const int result = receive_commands(session);
        if (result != 0) return result;
    }
    if (events & (POLLERR | POLLNVAL)) { errno = EPIPE; return -1; }
    if (events & POLLOUT) {
        const int64_t now = process_monotonic_ms();
        if (now < 0 || tcp_output_flush(&session->output, write_socket, session, now) < 0) return -1;
    }
    return 0;
}

void client_session_destroy(struct client_session *session)
{
    if (session == NULL) return;
    tcp_output_destroy(&session->output);
    camera_worker_destroy(session->dispatch.camera);
    free(session);
}
