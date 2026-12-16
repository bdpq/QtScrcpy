#include <QCoreApplication>
#include <QDebug>
#include <QThread>

#include "diaglog.h"
#include "videosocket.h"

VideoSocket::VideoSocket(QObject *parent) : QTcpSocket(parent)
{
}

VideoSocket::~VideoSocket()
{
}

qint32 VideoSocket::subThreadRecvData(quint8 *buf, qint32 bufSize)
{
    if (!buf) {
        return 0;
    }
    // this function cant call in main thread
    Q_ASSERT(QCoreApplication::instance()->thread() != QThread::currentThread());

    while (bytesAvailable() < bufSize) {
        if (!waitForReadyRead(-1)) {
            qsc::diagLog(QStringLiteral("SOCKET"),
                         QStringLiteral("video socket waitForReadyRead failed: error=%1 (%2) state=%3 bytesAvailable=%4")
                             .arg(static_cast<int>(error()))
                             .arg(errorString())
                             .arg(static_cast<int>(state()))
                             .arg(bytesAvailable()));
            return 0;
        }
    }

    // recv data
    return read((char *)buf, bufSize);
}
