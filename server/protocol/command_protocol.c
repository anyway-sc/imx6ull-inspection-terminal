#include "protocol/command_protocol.h"

#include <errno.h>
#include <limits.h>
#include <string.h>

static int parse_request_id(const char *text, size_t length, unsigned int *id)
{
    unsigned int number = 0;
    if (length == 0) return -1;
    for (size_t i = 0; i < length; ++i) {
        if (text[i] < '0' || text[i] > '9') return -1;
        const unsigned int digit = (unsigned int)(text[i] - '0');
        if (number > (UINT_MAX - digit) / 10) return -1;
        number = number * 10 + digit;
    }
    if (number == 0) return -1;
    *id = number;
    return 0;
}

enum command_parse_result command_parse(const char *line, size_t length, struct command *command)
{
    if (line == NULL || command == NULL) return COMMAND_BAD_REQUEST;
    if (length == 4 && memcmp(line, "PING", 4) == 0) {
        *command = (struct command){COMMAND_PING, 0};
        return COMMAND_PARSED;
    }
    static const struct {
        const char *prefix;
        enum command_kind kind;
    } commands[] = {
        {"READ_AP3216C ", COMMAND_READ_AP3216C},
        {"READ_ICM20608 ", COMMAND_READ_ICM20608},
        {"READ_DHT11 ", COMMAND_READ_DHT11},
        {"READ_SR04 ", COMMAND_READ_SR04},
        {"READ_SR501 ", COMMAND_READ_SR501},
        {"CAPTURE_JPEG ", COMMAND_CAPTURE_JPEG},
        {"PREVIEW_START ", COMMAND_PREVIEW_START},
        {"PREVIEW_FRAME ", COMMAND_PREVIEW_FRAME},
        {"PREVIEW_STOP ", COMMAND_PREVIEW_STOP}
    };
    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); ++i) {
        const size_t prefix = strlen(commands[i].prefix);
        if (length < prefix || memcmp(line, commands[i].prefix, prefix) != 0) continue;
        unsigned int id;
        if (parse_request_id(line + prefix, length - prefix, &id) < 0)
            return COMMAND_BAD_REQUEST;
        *command = (struct command){commands[i].kind, id};
        return COMMAND_PARSED;
    }
    return COMMAND_UNKNOWN;
}

void command_stream_init(struct command_stream *stream)
{
    memset(stream, 0, sizeof(*stream));
}

int command_stream_feed(struct command_stream *stream, const char *data, size_t length,
                        command_line_handler handler, void *context)
{
    if (stream == NULL || (data == NULL && length != 0) || handler == NULL) {
        errno = EINVAL;
        return -1;
    }
    if (stream->failed) { errno = EPROTO; return -1; }
    for (size_t i = 0; i < length; ++i) {
        if (data[i] == '\n') {
            stream->line[stream->used] = '\0';
            if (handler(context, stream->line, stream->used) < 0) {
                stream->failed = 1;
                return -1;
            }
            stream->used = 0;
        } else {
            if (stream->used >= sizeof(stream->line) - 1) {
                stream->failed = 1;
                errno = EMSGSIZE;
                return -1;
            }
            stream->line[stream->used++] = data[i];
        }
    }
    return 0;
}
