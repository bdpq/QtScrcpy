#ifndef EMBEDDEDRES_H
#define EMBEDDEDRES_H

#include <QString>

namespace qsc {

// 把编进 Qt 资源（:/adb/ 前缀）的运行期文件解到 %TEMP%/QtScrcpy，返回真实路径。
// 单文件打包（Enigma Virtual Box 等）时程序目录里的文件对子进程不可见，
// 必须落到真实磁盘上才能被 adb 之类的外部程序和 push 使用。
// 资源里没有该文件或解包失败时返回空字符串。
QString materializeEmbeddedFile(const QString &name);

// 解包目录（%TEMP%/QtScrcpy），不存在会创建
QString embeddedFileDir();

} // namespace qsc

#endif // EMBEDDEDRES_H
