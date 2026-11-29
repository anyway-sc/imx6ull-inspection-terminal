#define _GNU_SOURCE
#include "network/client_session.h"
#include "ipc/process_manager.h"
#include "peripherals/sensors/sensor_sampler.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define SERVER_PORT 9000

static volatile sig_atomic_t stop_requested;
static volatile sig_atomic_t signal_pipe = -1;

/* 信号处理器只设置标志并唤醒 poll，不使用锁、free 或 pthread_join。 */
static void request_shutdown(int number)
{
    const int saved_error = errno;
    if (number != SIGCHLD)
        stop_requested = 1;
    if (signal_pipe >= 0) {
        const char event = 'S';
        const ssize_t ignored = write((int)signal_pipe, &event, 1);
        (void)ignored;
    }
    errno = saved_error;
}

static int configure_descriptor(int fd)
{
    int flags = fcntl(fd, F_GETFL);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0)
        return -1;
    flags = fcntl(fd, F_GETFD);
    if (flags < 0 || fcntl(fd, F_SETFD, flags | FD_CLOEXEC) < 0)
        return -1;
    return 0;
}

static void drain_events(int fd)
{
    char events[64];
    for (;;) {
        const ssize_t result = read(fd, events, sizeof(events));
        if (result < 0 && errno == EINTR)
            continue;
        if (result <= 0)
            break;
    }
}

/* 主程序只调度事件与退出通知，连接状态由 client_session 统一管理。 */
static void handle_client(int fd, const char *device, struct sensor_sampler *sampler,
                           int events[2])
{
    struct client_session *session = client_session_create(fd, device, sampler);
    if (session == NULL) {
        perror("client_session_create");
        return;
    }
    while (!stop_requested) {
        struct pollfd descriptors[1 + CLIENT_SESSION_POLL_COUNT];
        descriptors[0] = (struct pollfd){events[0], POLLIN, 0};
        const int timeout = client_session_prepare(session, &descriptors[1]);
        if (timeout < 0) break;
        const int result = poll(descriptors, 1 + CLIENT_SESSION_POLL_COUNT, timeout);
        if (result < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (descriptors[0].revents & POLLIN) drain_events(events[0]);
        if (stop_requested) break;
        if (client_session_handle(session, &descriptors[1]) != 0) break;
    }
    shutdown(fd, SHUT_RDWR);
    if (stop_requested) sensor_sampler_request_stop(sampler);
    /* 子进程从未继承客户端 socket；回收后才接受下一连接。 */
    client_session_destroy(session);
}

static int create_listener(void)
{
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (fd < 0)
        return -1;
    int reuse = 1;
    struct sockaddr_in address;
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(SERVER_PORT);
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    if (configure_descriptor(fd) < 0 ||
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0 ||
        bind(fd, (const struct sockaddr *)&address, sizeof(address)) < 0 || listen(fd, 5) < 0) {
        const int error = errno;
        close(fd);
        errno = error;
        return -1;
    }
    return fd;
}

int main(int argc, char *argv[])
{
    if (argc > 2) {
        fprintf(stderr, "Usage: %s [/dev/videoX]\n", argv[0]);
        return EXIT_FAILURE;
    }
    const char *device = argc == 2 ? argv[1] : "/dev/video2";
    setvbuf(stdout, NULL, _IOLBF, 0);
    int events[2];
    if (pipe2(events, O_CLOEXEC | O_NONBLOCK) < 0) {
        perror("pipe");
        return EXIT_FAILURE;
    }
    int exit_status = EXIT_FAILURE;
    int listener = -1;
    struct sensor_sampler *sampler = NULL;
    if (configure_descriptor(events[0]) < 0 || configure_descriptor(events[1]) < 0)
        goto cleanup;
    signal_pipe = events[1];
    struct sigaction action;
    memset(&action, 0, sizeof(action));
    action.sa_handler = request_shutdown;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_NOCLDSTOP;
    if (sigaction(SIGINT, &action, NULL) < 0 || sigaction(SIGTERM, &action, NULL) < 0 ||
        sigaction(SIGCHLD, &action, NULL) < 0)
        goto cleanup;
    /* 管道读端关闭时由 write 返回 EPIPE，交给相机故障处理，不终止主服务。 */
    action.sa_handler = SIG_IGN;
    action.sa_flags = 0;
    if (sigaction(SIGPIPE, &action, NULL) < 0)
        goto cleanup;
    listener = create_listener();
    if (listener < 0) {
        perror("create_listener");
        goto cleanup;
    }
    sampler = sensor_sampler_create(NULL);
    if (sampler == NULL) {
        perror("sensor_sampler_create");
        goto cleanup;
    }
    printf("采集通信服务监听 IPv4 :%u；5 个传感器线程，连接后创建独立相机子进程。\n",
           (unsigned int)SERVER_PORT);
    exit_status = EXIT_SUCCESS;
    while (!stop_requested) {
        process_manager_reap_lingering();
        struct pollfd descriptors[2] = {{listener, POLLIN, 0}, {events[0], POLLIN, 0}};
        const int result = poll(descriptors, 2, -1);
        if (result < 0) {
            if (errno == EINTR)
                continue;
            exit_status = EXIT_FAILURE;
            break;
        }
        if (descriptors[1].revents & POLLIN)
            drain_events(events[0]);
        if (stop_requested)
            break;
        if (descriptors[0].revents & POLLIN) {
            int client = accept4(listener, NULL, NULL, SOCK_CLOEXEC | SOCK_NONBLOCK);
            if (client < 0) {
                if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)
                    continue;
                exit_status = EXIT_FAILURE;
                break;
            }
            if (configure_descriptor(client) == 0) {
                puts("客户端已连接，创建相机进程通道。");
                handle_client(client, device, sampler, events);
            }
            close(client);
            puts("连接资源已回收，等待下一次连接。");
        }
        if (descriptors[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
            exit_status = EXIT_FAILURE;
            break;
        }
    }
cleanup:
    sensor_sampler_destroy(sampler);
    if (listener >= 0)
        close(listener);
    signal_pipe = -1;
    close(events[1]);
    close(events[0]);
    return exit_status;
}
