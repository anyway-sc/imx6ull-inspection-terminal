#ifndef VEHICLE_CLIENT_SESSION_H
#define VEHICLE_CLIENT_SESSION_H

struct sensor_sampler;
struct pollfd;
struct client_session;

/* 描述符依次为 TCP、相机结果读端、相机任务写端。 */
#define CLIENT_SESSION_POLL_COUNT 3u

/* 借用非阻塞 client fd 和采集器；独占相机代理、输入半行与发送队列。 */
struct client_session *client_session_create(int fd, const char *device, struct sensor_sampler *sampler);
/* 推进相机/排队回复，填充描述符；返回 poll 等待毫秒数，出错为 -1。 */
int client_session_prepare(struct client_session *session, struct pollfd *descriptors);
/* 处理本轮事件，每轮最多读 256 字节，写预算由 tcp_output 限制。
 * 返回 0 继续、1 对端关闭、-1 错误；调用者在非零返回时结束会话。 */
int client_session_handle(struct client_session *session, const struct pollfd *descriptors);
/* 释放相机与所有输入/输出状态；fd 的 shutdown/close 由调用者负责。 */
void client_session_destroy(struct client_session *session);

#endif
