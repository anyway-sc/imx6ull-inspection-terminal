#include "protocol/protocol_parser.h"
#include "network/device_connection.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>
#include <cstdio>
#include <cstdlib>
#include <functional>

static void require(bool value)
{
    if (!value) { std::fputs("协议检查失败\n", stderr); std::abort(); }
}

static void waitFor(const std::function<bool()> &predicate)
{
    QElapsedTimer timer;
    timer.start();
    while (!predicate() && timer.elapsed() < 3000) {
        QCoreApplication::processEvents();
        QThread::msleep(1);
    }
    require(predicate());
}

static void checkEverySplit()
{
    const QByteArray jpeg("\xff\xd8\n\0XYZ\xff\xd9", 9);
    const QByteArray wire = "JPEG 9 9\n" + jpeg + "PONG\nSR501 10 1\n";
    for (qsizetype split=0; split<=wire.size(); ++split) {
        ProtocolParser parser;
        int headers=0, images=0, texts=0;
        auto consume=[&]() {
            for (;;) {
                auto message=parser.next();
                if (message.kind==ProtocolParser::Kind::NeedMore) return;
                require(message.kind!=ProtocolParser::Kind::Error);
                if (message.kind==ProtocolParser::Kind::JpegStarted) {
                    require(message.id==9 && message.length==9 && parser.receivingJpeg());
                    ++headers;
                } else if (message.kind==ProtocolParser::Kind::Jpeg) {
                    require(message.id==9 && message.data==jpeg);
                    ++images;
                } else {
                    require(message.kind==ProtocolParser::Kind::Text);
                    require(message.data==(texts==0 ? "PONG" : "SR501 10 1"));
                    ++texts;
                }
            }
        };
        parser.append(wire.left(split)); consume();
        parser.append(wire.mid(split)); consume();
        require(headers==1 && images==1 && texts==2 && !parser.receivingJpeg());
    }
}

static void checkLimitsAndReset()
{
    ProtocolParser parser;
    for (const QByteArray &header : {QByteArray("JPEG 0 8\n"), QByteArray("JPEG 1 0\n"),
            QByteArray("JPEG 1 4194305\n"), QByteArray("JPEG 4294967296 8\n"),
            QByteArray("JPEG 1 +8\n"), QByteArray("JPEG  1 8\n")}) {
        parser.append(header);
        require(parser.next().error==ProtocolParser::Error::InvalidJpegHeader);
        parser.reset();
    }
    parser.append(QByteArray(127, 'x'));
    require(parser.next().kind==ProtocolParser::Kind::NeedMore);
    parser.append("\n");
    require(parser.next().kind==ProtocolParser::Kind::Text);
    parser.append(QByteArray(128, 'x'));
    require(parser.next().error==ProtocolParser::Error::LineTooLong);
    parser.reset();
    parser.append("JPEG 1 4194304\n");
    require(parser.next().kind==ProtocolParser::Kind::JpegStarted);
    parser.append("partial");
    require(parser.next().kind==ProtocolParser::Kind::NeedMore);
    parser.reset();
    parser.append("PONG\n");
    require(parser.next().data=="PONG" && !parser.receivingJpeg());
}

static void checkConnectionDispatch()
{
    QTcpServer server;
    require(server.listen(QHostAddress::LocalHost,0));
    DeviceConnection connection;
    int texts=0, errors=0;
    QObject::connect(&connection,&DeviceConnection::textReceived,[&](const QByteArray &line) {
        require(line=="PONG");
        ++texts;
        connection.resetReceiveState(); // 停止本轮派发，防止重置后的旧缓存继续回调。
    });
    QObject::connect(&connection,&DeviceConnection::protocolError,[&](ProtocolParser::Error) { ++errors; });
    connection.connectToHost("127.0.0.1",server.serverPort());
    waitFor([&]{return connection.state()==QAbstractSocket::ConnectedState && server.hasPendingConnections();});
    QTcpSocket *peer=server.nextPendingConnection();
    peer->write("PONG\nPONG\n");
    peer->flush();
    waitFor([&]{return texts==1;});
    require(texts==1);
    peer->write("JPEG 0 4\n"); peer->flush();
    waitFor([&]{return errors==1;});
    require(connection.state()==QAbstractSocket::UnconnectedState);
    peer->deleteLater();
}

int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
    checkEverySplit();
    checkLimitsAndReset();
    checkConnectionDispatch();
    std::puts("通过：任意分段、图片与文本合并、长度边界、重置及连接消息派发");
    return 0;
}
