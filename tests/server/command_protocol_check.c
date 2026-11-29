#ifdef NDEBUG
#undef NDEBUG
#endif
#include "protocol/command_protocol.h"

#include <assert.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static void check_commands(void)
{
    static const struct {
        const char *text;
        enum command_kind kind;
    } cases[] = {
        {"READ_AP3216C 9", COMMAND_READ_AP3216C},
        {"READ_ICM20608 9", COMMAND_READ_ICM20608},
        {"READ_DHT11 9", COMMAND_READ_DHT11},
        {"READ_SR04 9", COMMAND_READ_SR04},
        {"READ_SR501 9", COMMAND_READ_SR501},
        {"CAPTURE_JPEG 9", COMMAND_CAPTURE_JPEG},
        {"PREVIEW_START 9", COMMAND_PREVIEW_START},
        {"PREVIEW_FRAME 9", COMMAND_PREVIEW_FRAME},
        {"PREVIEW_STOP 9", COMMAND_PREVIEW_STOP}
    };
    struct command command;
    assert(command_parse("PING", 4, &command) == COMMAND_PARSED);
    assert(command.kind == COMMAND_PING && command.id == 0);
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        assert(command_parse(cases[i].text, strlen(cases[i].text), &command) == COMMAND_PARSED);
        assert(command.kind == cases[i].kind && command.id == 9);
    }
    char boundary[64];
    snprintf(boundary, sizeof(boundary), "READ_SR04 %u", UINT_MAX);
    assert(command_parse(boundary, strlen(boundary), &command) == COMMAND_PARSED && command.id == UINT_MAX);
    strcat(boundary, "0");
    assert(command_parse(boundary, strlen(boundary), &command) == COMMAND_BAD_REQUEST);
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        static const char *const invalid[] = {"", "0", "-1", "+1", " 1", "1 ", "1x", "1\r"};
        const size_t prefix = strlen(cases[i].text) - 1;
        for (size_t j = 0; j < sizeof(invalid) / sizeof(invalid[0]); ++j) {
            memcpy(boundary, cases[i].text, prefix);
            strcpy(boundary + prefix, invalid[j]);
            command = (struct command){COMMAND_PING, 42};
            assert(command_parse(boundary, strlen(boundary), &command) == COMMAND_BAD_REQUEST);
            assert(command.kind == COMMAND_PING && command.id == 42);
        }
    }
    const char nul[] = "READ_SR04 1\0";
    assert(command_parse(nul, sizeof(nul) - 1, &command) == COMMAND_BAD_REQUEST);
    assert(command_parse("WHAT", 4, &command) == COMMAND_UNKNOWN);
    assert(command_parse("PING 1", 6, &command) == COMMAND_UNKNOWN);
    assert(command_parse("READ_SR04", 9, &command) == COMMAND_UNKNOWN);
    assert(command_parse("", 0, &command) == COMMAND_UNKNOWN);
}

struct capture {
    unsigned int calls;
    int reject;
};

static int collect(void *context, const char *line, size_t length)
{
    struct capture *capture = context;
    static const char *const expected[] = {"PING", "READ_SR04 12", "", "READ_DHT11 13"};
    if (capture->reject) { errno = ENOBUFS; return -1; }
    assert(capture->calls < sizeof(expected) / sizeof(expected[0]));
    assert(length == strlen(expected[capture->calls]));
    assert(memcmp(line, expected[capture->calls], length) == 0);
    assert(line[length] == '\0');
    ++capture->calls;
    return 0;
}

static void check_stream_splits(void)
{
    const char wire[] = "PING\nREAD_SR04 12\n\nREAD_DHT11 13\n";
    for (size_t split = 0; split <= sizeof(wire) - 1; ++split) {
        struct command_stream stream;
        struct capture capture = {0};
        command_stream_init(&stream);
        assert(command_stream_feed(&stream, wire, split, collect, &capture) == 0);
        assert(command_stream_feed(&stream, wire + split, sizeof(wire) - 1 - split, collect, &capture) == 0);
        assert(capture.calls == 4 && stream.used == 0);
    }
    struct command_stream stream;
    struct capture capture = {0};
    command_stream_init(&stream);
    for (size_t i = 0; i < sizeof(wire) - 1; ++i)
        assert(command_stream_feed(&stream, wire + i, 1, collect, &capture) == 0);
    assert(capture.calls == 4 && stream.used == 0);
}

static int count_line(void *context, const char *line, size_t length)
{
    size_t *calls = context;
    assert(length == COMMAND_LINE_CAPACITY - 1 && line[length] == '\0');
    ++*calls;
    return 0;
}

static void check_failure_and_reset(void)
{
    struct command_stream stream;
    char maximum[COMMAND_LINE_CAPACITY];
    memset(maximum, 'x', sizeof(maximum));
    size_t calls = 0;
    command_stream_init(&stream);
    assert(command_stream_feed(&stream, maximum, sizeof(maximum) - 1, count_line, &calls) == 0);
    assert(calls == 0);
    assert(command_stream_feed(&stream, "\n", 1, count_line, &calls) == 0 && calls == 1);
    assert(command_stream_feed(&stream, maximum, sizeof(maximum), count_line, &calls) == -1 && errno == EMSGSIZE);
    assert(command_stream_feed(&stream, "\nPING\n", 6, count_line, &calls) == -1 && calls == 1);
    command_stream_init(&stream);
    struct capture capture = {0, 1};
    assert(command_stream_feed(&stream, "PING\nPING\n", 10, collect, &capture) == -1 && errno == ENOBUFS);
    capture.reject = 0;
    assert(command_stream_feed(&stream, "PING\n", 5, collect, &capture) == -1 && capture.calls == 0);
    command_stream_init(&stream);
    assert(command_stream_feed(&stream, "READ_SR", 7, collect, &capture) == 0);
    command_stream_init(&stream); /* 新连接不能保留上个连接的半行。 */
    assert(command_stream_feed(&stream, "PING\n", 5, collect, &capture) == 0 && capture.calls == 1);
}

int main(void)
{
    check_commands();
    check_stream_splits();
    check_failure_and_reset();
    puts("通过：全部命令、编号边界、任意分段/合并、超长输入、回调失败及连接状态重置");
    return 0;
}
