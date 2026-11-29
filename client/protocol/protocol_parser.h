#ifndef VEHICLE_PROTOCOL_PARSER_H
#define VEHICLE_PROTOCOL_PARSER_H

#include <QByteArray>
#include <QtGlobal>

namespace WireProtocol {
constexpr quint32 MaxJpegBytes = 4u * 1024u * 1024u;
bool parseUnsignedField(const QByteArray &field, quint32 *value);
bool parseSignedField(const QByteArray &field, qint32 *value);
}

/* 只负责字节流分帧，不持有 socket、定时器或界面对象。 */
class ProtocolParser
{
public:
    enum class Kind { NeedMore, Text, JpegStarted, Jpeg, Error };
    enum class Error { None, LineTooLong, InvalidJpegHeader };
    struct Message {
        Kind kind = Kind::NeedMore;
        QByteArray data;
        quint32 id = 0;
        quint32 length = 0;
        Error error = Error::None;
    };

    void append(const QByteArray &data);
    Message next();
    bool receivingJpeg() const { return jpegLength != 0; }
    void reset();

private:
    QByteArray buffer;
    quint32 jpegId = 0;
    quint32 jpegLength = 0;
    Error failed = Error::None;
};

#endif
