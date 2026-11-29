#include "protocol/protocol_parser.h"
#include <QList>

bool WireProtocol::parseUnsignedField(const QByteArray &field, quint32 *value)
{
    if (field.isEmpty()) return false;
    for (char ch : field)
        if (ch < '0' || ch > '9') return false;
    bool ok = false;
    const auto parsed = field.toUInt(&ok, 10);
    if (ok) *value = parsed;
    return ok;
}

bool WireProtocol::parseSignedField(const QByteArray &field, qint32 *value)
{
    if (field.isEmpty()) return false;
    const qsizetype first = field[0] == '-' ? 1 : 0;
    if (first == field.size()) return false;
    for (qsizetype i = first; i < field.size(); ++i)
        if (field[i] < '0' || field[i] > '9') return false;
    bool ok = false;
    const int parsed = field.toInt(&ok, 10);
    if (ok) *value = parsed;
    return ok;
}

void ProtocolParser::append(const QByteArray &data)
{
    if (failed == Error::None) buffer.append(data);
}

ProtocolParser::Message ProtocolParser::next()
{
    if (failed != Error::None) return {Kind::Error, {}, 0, 0, failed};
    if (jpegLength != 0) {
        if (buffer.size() < jpegLength) return {};
        Message result{Kind::Jpeg, buffer.left(jpegLength), jpegId, jpegLength};
        buffer.remove(0, jpegLength);
        jpegId = jpegLength = 0;
        return result;
    }
    const auto end = buffer.indexOf('\n');
    if (end > 127 || (end < 0 && buffer.size() > 127)) {
        failed = Error::LineTooLong;
        return {Kind::Error, {}, 0, 0, failed};
    }
    if (end < 0) return {};
    const QByteArray line = buffer.left(end);
    buffer.remove(0, end + 1);
    const auto fields = line.split(' ');
    if (fields[0] != "JPEG") return {Kind::Text, line};
    quint32 id = 0, length = 0;
    if (fields.size() != 3 || !WireProtocol::parseUnsignedField(fields[1], &id) || id == 0 ||
        !WireProtocol::parseUnsignedField(fields[2], &length) || length == 0 ||
        length > WireProtocol::MaxJpegBytes) {
        failed = Error::InvalidJpegHeader;
        return {Kind::Error, {}, 0, 0, failed};
    }
    jpegId = id;
    jpegLength = length;
    return {Kind::JpegStarted, {}, id, length};
}

void ProtocolParser::reset()
{
    buffer.clear();
    jpegId = jpegLength = 0;
    failed = Error::None;
}
