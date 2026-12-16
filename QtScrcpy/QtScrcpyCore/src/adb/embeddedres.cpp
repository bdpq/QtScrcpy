#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include "embeddedres.h"

namespace qsc {

QString embeddedFileDir()
{
    const QString dir = QDir(QDir::tempPath()).absoluteFilePath("QtScrcpy");
    QDir().mkpath(dir);
    return dir;
}

static bool extractOne(const QString &resourcePrefix, const QString &name, QString *outPath)
{
    const QString src = resourcePrefix + name;
    if (!QFile::exists(src)) {
        return false;
    }
    const QString dst = embeddedFileDir() + "/" + name;
    QFileInfo srcInfo(src);
    QFileInfo dstInfo(dst);
    if (!(dstInfo.isFile() && dstInfo.size() == srcInfo.size())) {
        QFile::remove(dst);
        if (!QFile::copy(src, dst)) {
            qWarning() << "extract embedded file failed:" << dst;
            return false;
        }
    }
    if (outPath) {
        *outPath = dst;
    }
    return true;
}

QString materializeEmbeddedFile(const QString &name)
{
    QString path;
    if (!extractOne(":/adb/", name, &path)) {
        return QString();
    }
#ifdef Q_OS_WIN32
    // adb.exe 依赖同目录的这两个 DLL
    if (name.compare("adb.exe", Qt::CaseInsensitive) == 0) {
        extractOne(":/adb/", "AdbWinApi.dll", nullptr);
        extractOne(":/adb/", "AdbWinUsbApi.dll", nullptr);
    }
#endif
    return path;
}

} // namespace qsc
