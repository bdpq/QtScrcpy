#include "diaglog.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QMutexLocker>
#include <QThread>

namespace {

QMutex g_mutex;
QString g_filePath;
bool g_initialized = false;
bool g_disabled = false;

QString buildPath()
{
    QDir dir(QDir::tempPath());
    const QString sub = QStringLiteral("QtScrcpy");
    if (!dir.exists(sub)) {
        dir.mkpath(sub);
    }
    dir.cd(sub);
    return dir.absoluteFilePath(QStringLiteral("qtsc_diag.log"));
}

void ensureInitializedLocked()
{
    if (g_initialized) {
        return;
    }
    g_initialized = true;

    g_filePath = buildPath();
    QFile file(g_filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        g_disabled = true;
        qWarning() << "[diag] cannot open diag log:" << g_filePath;
        return;
    }
    const QString header = QStringLiteral(
                               "# QtScrcpy diagnostic log\n"
                               "# started: %1\n"
                               "# app: %2\n"
                               "# pid: %3\n")
                               .arg(QDateTime::currentDateTime().toString(Qt::ISODate),
                                    QCoreApplication::applicationFilePath())
                               .arg(QCoreApplication::applicationPid());
    file.write(header.toUtf8());
    file.close();
}

}  // namespace

namespace qsc {

QString diagLogFilePath()
{
    QMutexLocker locker(&g_mutex);
    ensureInitializedLocked();
    return g_filePath;
}

void diagLog(const QString &tag, const QString &message)
{
    QMutexLocker locker(&g_mutex);
    ensureInitializedLocked();
    if (g_disabled) {
        return;
    }

    const QString threadId = QString::number(reinterpret_cast<quintptr>(QThread::currentThreadId()), 16);
    const QString stamp = QDateTime::currentDateTime().toString("HH:mm:ss.zzz");
    const QString line = QStringLiteral("[%1][T%2][%3] %4\n").arg(stamp, threadId, tag, message);

    QFile file(g_filePath);
    if (!file.open(QIODevice::Append | QIODevice::Text)) {
        return;
    }
    file.write(line.toUtf8());
    file.close();
}

}  // namespace qsc
