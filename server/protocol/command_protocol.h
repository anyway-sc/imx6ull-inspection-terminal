#ifndef VEHICLE_COMMAND_PROTOCOL_H
#define VEHICLE_COMMAND_PROTOCOL_H

#include <stddef.h>

#define COMMAND_LINE_CAPACITY 128u

enum command_kind {
    COMMAND_PING,
    COMMAND_READ_AP3216C, COMMAND_READ_ICM20608, COMMAND_READ_DHT11,
    COMMAND_READ_SR04, COMMAND_READ_SR501,
    COMMAND_CAPTURE_JPEG, COMMAND_PREVIEW_START, COMMAND_PREVIEW_FRAME, COMMAND_PREVIEW_STOP
};

struct command {
    enum command_kind kind;
    unsigned int id;
};

enum command_parse_result { COMMAND_PARSED, COMMAND_BAD_REQUEST, COMMAND_UNKNOWN };

/* 输入不要求 NUL 结尾；只在成功时修改 command，不访问设备或连接。 */
enum command_parse_result command_parse(const char *line, size_t length, struct command *command);

struct command_stream {
    char line[COMMAND_LINE_CAPACITY];
    size_t used;
    int failed;
};

/* 同步消费完整行，line 仅在回调期间有效；返回负数终止本连接。 */
typedef int (*command_line_handler)(void *context, const char *line, size_t length);
void command_stream_init(struct command_stream *stream);
/* 保留半行；超过 127 字节或回调失败后锁定为失败，不再执行后续命令。 */
int command_stream_feed(struct command_stream *stream, const char *data, size_t length,
                        command_line_handler handler, void *context);

#endif
