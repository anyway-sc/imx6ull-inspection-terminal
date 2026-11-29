#include "network/device_connection.h"
#include <QTcpSocket>

DeviceConnection::DeviceConnection(QObject *parent)
    : QObject(parent), socket(new QTcpSocket(this))
{
    socket->setReadBufferSize(WireProtocol::MaxJpegBytes + 128);
    connect(socket, &QTcpSocket::readyRead, this, &DeviceConnection::readAvailable);
    connect(socket, &QTcpSocket::connected, this, &DeviceConnection::connected);
    connect(socket, &QTcpSocket::disconnected, this, [this]() {
        resetReceiveState();
        emit disconnected();
    });
    connect(socket, &QTcpSocket::errorOccurred, this, &DeviceConnection::errorOccurred);
}

QAbstractSocket::SocketState DeviceConnection::state() const { return socket->state(); }
QString DeviceConnection::errorString() const { return socket->errorString(); }
void DeviceConnection::connectToHost(const QString &host, quint16 port)
{
    resetReceiveState();
    socket->connectToHost(host, port);
}
void DeviceConnection::disconnectFromHost() { socket->disconnectFromHost(); }
void DeviceConnection::abort()
{
    resetReceiveState();
    socket->abort();
}
qint64 DeviceConnection::write(const QByteArray &data) { return socket->write(data); }
qint64 DeviceConnection::write(const char *data, qint64 length) { return socket->write(data, length); }
void DeviceConnection::resetReceiveState()
{
    ++receiveGeneration;
    parser.reset();
}

void DeviceConnection::readAvailable()
{
    parser.append(socket->readAll());
    const quint64 generation = receiveGeneration;
    for (;;) {
        const auto message = parser.next();
        switch (message.kind) {
        case ProtocolParser::Kind::NeedMore: return;
        case ProtocolParser::Kind::Text: emit textReceived(message.data); break;
        case ProtocolParser::Kind::JpegStarted: emit jpegStarted(message.id, message.length); break;
        case ProtocolParser::Kind::Jpeg: emit jpegReceived(message.id, message.data); break;
        case ProtocolParser::Kind::Error:
            abort();
            emit protocolError(message.error);
            return;
        }
        // 信号槽可能断开连接或重置协议，不能再派发上一连接的缓存。
        if (receiveGeneration != generation || state() != QAbstractSocket::ConnectedState)
            return;
    }
}
