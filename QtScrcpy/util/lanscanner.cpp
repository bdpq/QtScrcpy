#include "lanscanner.h"

#include <QTcpSocket>
#include <QTimer>
#include <QNetworkInterface>
#include <QHostAddress>

#include <QDebug>

LanScanner::LanScanner(QObject *parent) : QObject(parent)
{
}

LanScanner::~LanScanner()
{
    stop();
}

bool LanScanner::isScanning() const
{
    return m_scanning;
}

QList<LanScanner::Network> LanScanner::localNetworks() const
{
    QList<Network> nets;
    const QList<QNetworkInterface> ifaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &iface : ifaces) {
        if (!(iface.flags() & QNetworkInterface::IsUp)) {
            continue;
        }
        if (iface.flags() & QNetworkInterface::IsLoopBack) {
            continue;
        }
        const QList<QNetworkAddressEntry> entries = iface.addressEntries();
        for (const QNetworkAddressEntry &entry : entries) {
            const QHostAddress ip = entry.ip();
            const QHostAddress mask = entry.netmask();
            if (ip.protocol() != QAbstractSocket::IPv4Protocol || mask.isNull()) {
                continue;
            }
            // 跳过 0.0.0.0 / 无有效掩码的条目
            if (ip.toIPv4Address() == 0) {
                continue;
            }
            nets.append({ ip, mask });
        }
    }
    return nets;
}

QList<quint32> LanScanner::buildTargets(const Network &net) const
{
    QList<quint32> targets;
    const quint32 ip = net.address.toIPv4Address();
    const quint32 mask = net.netmask.toIPv4Address();
    if (ip == 0 || mask == 0) {
        return targets;
    }

    const quint32 network = ip & mask;
    const quint32 broadcast = network | (~mask);
    // 跳过网络号与广播地址；限制单个网段最多 4096 个地址，避免 /8 之类巨型网段
    quint32 begin = network + 1;
    quint32 end = broadcast; // 不含
    if ((quint64)end - begin > 4096) {
        // 网段过大时回退为只扫描本机 IP（end = ip + 1，循环不含 end）
        begin = ip;
        end = ip + 1;
    }
    for (quint32 a = begin; a < end; ++a) {
        targets.append(a);
    }
    return targets;
}

void LanScanner::start(quint16 port, int timeoutMs, int maxParallel)
{
    if (m_scanning) {
        return;
    }
    m_port = port;
    m_timeoutMs = timeoutMs > 0 ? timeoutMs : 600;
    m_maxParallel = maxParallel > 0 ? maxParallel : 48;
    m_found.clear();
    m_scanned = 0;

    const QList<Network> nets = localNetworks();
    QSet<quint32> seen;
    for (const Network &net : nets) {
        const QList<quint32> targets = buildTargets(net);
        for (quint32 t : targets) {
            if (!seen.contains(t)) {
                seen.insert(t);
                m_pending.append(t);
            }
        }
    }
    m_total = m_pending.size();

    if (m_total == 0) {
        emit progress(0, 0);
        emit finished(QStringList());
        return;
    }

    m_scanning = true;
    emit progress(0, m_total);
    schedule();
}

void LanScanner::stop()
{
    if (!m_scanning) {
        return;
    }
    m_scanning = false;
    m_pending.clear();
    const QList<QTcpSocket *> sockets = m_timers.keys();
    for (QTcpSocket *socket : sockets) {
        releaseOne(socket);
    }
    finish();
}

void LanScanner::schedule()
{
    while (m_scanning && !m_pending.isEmpty() && m_timers.size() < m_maxParallel) {
        const quint32 ip = m_pending.takeFirst();
        const QString ipStr = QHostAddress(ip).toString();

        QTcpSocket *socket = new QTcpSocket(this);
        QTimer *timer = new QTimer(this);
        timer->setSingleShot(true);

        m_timers.insert(socket, timer);
        m_byTimer.insert(timer, socket);
        m_socketIp.insert(socket, ipStr);

        connect(socket, &QTcpSocket::connected, this, &LanScanner::onConnected);
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
        connect(socket, &QAbstractSocket::errorOccurred, this, &LanScanner::onSocketError);
#else
        connect(socket, SIGNAL(error(QAbstractSocket::SocketError)), this, SLOT(onSocketError()));
#endif
        connect(timer, &QTimer::timeout, this, &LanScanner::onTimeout);

        socket->connectToHost(QHostAddress(ip), m_port);
        timer->start(m_timeoutMs);
    }

    if (m_scanning && m_pending.isEmpty() && m_timers.isEmpty()) {
        finish();
    }
}

void LanScanner::releaseOne(QTcpSocket *socket)
{
    if (!m_timers.contains(socket)) {
        return;
    }
    QTimer *timer = m_timers.take(socket);
    m_byTimer.remove(timer);
    m_socketIp.remove(socket);

    disconnect(socket, nullptr, this, nullptr);
    disconnect(timer, nullptr, this, nullptr);
    timer->stop();
    socket->abort();
    socket->deleteLater();
    timer->deleteLater();

    ++m_scanned;
    emit progress(m_scanned, m_total);
    schedule();
}

void LanScanner::onConnected()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket) {
        return;
    }
    const QString ip = m_socketIp.value(socket);
    if (!ip.isEmpty() && !m_found.contains(ip)) {
        m_found.insert(ip);
        emit deviceFound(ip);
    }
    releaseOne(socket);
}

void LanScanner::onSocketError()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (socket) {
        releaseOne(socket);
    }
}

void LanScanner::onTimeout()
{
    QTimer *timer = qobject_cast<QTimer *>(sender());
    if (!timer) {
        return;
    }
    if (m_byTimer.contains(timer)) {
        releaseOne(m_byTimer.value(timer));
    }
}

void LanScanner::finish()
{
    m_scanning = false;
    QStringList ips = m_found.values();
    ips.sort();
    emit finished(ips);
}
