#ifndef VEHICLE_DEVICE_CONNECTION_H
#define VEHICLE_DEVICE_CONNECTION_H

#include "protocol/protocol_parser.h"
#include <QAbstractSocket>
#include <QObject>

class QTcpSocket;

/* 负责连接与协议消息派发；场景定时和界面显示由调用者管理。 */
class DeviceConnection final : public QObject
{
    Q_OBJECT
public:
    explicit DeviceConnection(QObject *parent = nullptr);
    QAbstractSocket::SocketState state() const;
    QString errorString() const;
    void connectToHost(const QString &host, quint16 port);
    void disconnectFromHost();
    void abort();
    qint64 write(const QByteArray &data);
    qint64 write(const char *data, qint64 length);
    bool receivingJpeg() const { return parser.receivingJpeg(); }
    void resetReceiveState();

signals:
    void connected();
    void disconnected();
    void errorOccurred(QAbstractSocket::SocketError error);
    void textReceived(const QByteArray &line);
    void jpegStarted(quint32 id, quint32 length);
    void jpegReceived(quint32 id, const QByteArray &data);
    void protocolError(ProtocolParser::Error error);

private:
    void readAvailable();
    QTcpSocket *socket;
    ProtocolParser parser;
    quint64 receiveGeneration = 0;
};

#endif
