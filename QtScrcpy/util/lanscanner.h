#ifndef LANSCANNER_H
#define LANSCANNER_H

#include <QObject>
#include <QHostAddress>
#include <QList>
#include <QMap>
#include <QSet>
#include <QStringList>

class QTcpSocket;
class QTimer;

// 局域网无线设备扫描器
//
// 原理：Android 开启「无线调试 / adb tcpip」后，adbd 会在 TCP 端口（默认 5555）
// 上监听。扫描本机所在网段内该端口可达的主机，即认为是一台可被 adb connect
// 的无线设备。
//
// 实现采用非阻塞 QTcpSocket + 定时器超时，限制并发数，避免阻塞 UI 线程；
// 扫描结果通过信号异步回报，调用方无需关心线程细节。
class LanScanner : public QObject
{
    Q_OBJECT

public:
    explicit LanScanner(QObject *parent = nullptr);
    ~LanScanner();

    bool isScanning() const;

    // 开始扫描。port 为目标端口；timeoutMs 为单个连接超时；maxParallel 为并发数。
    void start(quint16 port = 5555, int timeoutMs = 600, int maxParallel = 48);

    // 中止扫描（已发现的结果保留）。
    void stop();

signals:
    // 发现一台设备（ip 为纯 IPv4 字符串，不含端口）。
    void deviceFound(const QString &ip);
    // 每完成一个目标的探测，用于进度显示。
    void progress(int scanned, int total);
    // 扫描结束，返回全部发现的 IP（已排序、去重）。
    void finished(const QStringList &ips);

private slots:
    void onConnected();
    void onSocketError();
    void onTimeout();

private:
    struct Network
    {
        QHostAddress address;
        QHostAddress netmask;
    };

    QList<Network> localNetworks() const;
    QList<quint32> buildTargets(const Network &net) const;
    void schedule();
    void releaseOne(QTcpSocket *socket);
    void finish();

private:
    quint16 m_port = 5555;
    int m_timeoutMs = 600;
    int m_maxParallel = 48;
    bool m_scanning = false;

    QList<quint32> m_pending;              // 待探测的 IPv4（主机字节序 quint32）
    QMap<QTcpSocket *, QTimer *> m_timers; // socket -> 超时定时器
    QMap<QTimer *, QTcpSocket *> m_byTimer;
    QMap<QTcpSocket *, QString> m_socketIp; // socket -> 目标 IP 字符串
    QSet<QString> m_found;
    int m_scanned = 0;
    int m_total = 0;
};

#endif // LANSCANNER_H
