#ifndef DIAGLOG_H
#define DIAGLOG_H

#include <QString>

namespace qsc {

/**
 * 会话诊断日志。
 *
 * 输出位置：<临时目录>/QtScrcpy/qtsc_diag.log
 * 每次程序启动时清空，用于定位“锁屏/解锁后投屏断开”这类时序问题。
 * 线程安全，可从任意线程调用。
 */
void diagLog(const QString &tag, const QString &message);

/** 诊断日志的完整路径（首次调用时创建目录） */
QString diagLogFilePath();

}  // namespace qsc

#endif  // DIAGLOG_H
