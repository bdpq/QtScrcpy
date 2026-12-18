#ifndef FOLDERPUSHDIALOG_H
#define FOLDERPUSHDIALOG_H

#include <QDialog>
#include <QElapsedTimer>
#include <QVector>

#include "adbprocess.h"

class QLineEdit;
class QPushButton;
class QProgressBar;
class QLabel;
class QPlainTextEdit;
class QRadioButton;
class QTimer;

// 文件夹递归传输：逐文件推送 + 字节级进度 + 可取消
// 同名文件夹冲突策略：合并 / 时间戳重命名 / 取消
class FolderPushDialog : public QDialog
{
    Q_OBJECT

public:
    enum Mode {
        FolderMode,
        FileMode,
    };

    explicit FolderPushDialog(const QString &serial, Mode mode = FolderMode, QWidget *parent = nullptr);
    ~FolderPushDialog();

private slots:
    void browseLocal();
    void startPush();
    void cancelPush();
    void onAdbResult(qsc::AdbProcess::ADB_EXEC_RESULT result);
    void onProbeResult(qsc::AdbProcess::ADB_EXEC_RESULT result);
    void pollProgress();

private:
    enum Stage {
        StageIdle,
        StageCheckDir,
        StageRename,
        StagePush,
    };

    enum ConflictPolicy {
        ConflictMerge,
        ConflictTimestamp,
        ConflictCancel,
    };

    struct FileTask {
        QString localPath;
        QString relPath;   // posix 相对路径
        qint64 size = 0;
        QString remotePath;
    };

    void setupUi();
    void appendLog(const QString &text);
    void setBusy(bool busy, const QString &hint = QString());
    void resetTransferState();
    bool buildFileList(QString *error);
    void checkRemoteDir();
    void beginRename();
    void beginPush();
    void pushNextFile();
    void finishPush(bool ok, const QString &hint = QString());
    ConflictPolicy conflictPolicy() const;
    QString normalizeRemoteBase(const QString &text) const;
    void updateProgressBar();
    static QString humanSize(qint64 bytes);

    QString m_serial;
    Mode m_mode = FolderMode;
    Stage m_stage = StageIdle;
    bool m_cancelled = false;

    QString m_localDir;
    QString m_remoteBase;
    QString m_remoteDir;
    QVector<FileTask> m_files;
    qint64 m_totalBytes = 0;
    qint64 m_bytesDone = 0;
    int m_fileIndex = 0;
    qint64 m_curFileRemoteBytes = 0;
    QElapsedTimer m_probeElapsed;  // 探测计时，防止 stat 卡死导致进度停滞

    qsc::AdbProcess *m_adb = nullptr;    // 传输/命令
    qsc::AdbProcess *m_probe = nullptr;  // 轮询远端文件大小
    QTimer *m_pollTimer = nullptr;

    QLineEdit *m_localEdit = nullptr;
    QLineEdit *m_remoteEdit = nullptr;
    QPushButton *m_browseBtn = nullptr;
    QPushButton *m_startBtn = nullptr;
    QPushButton *m_cancelBtn = nullptr;
    QProgressBar *m_bar = nullptr;
    QLabel *m_status = nullptr;
    QPlainTextEdit *m_log = nullptr;
    QRadioButton *m_mergeRadio = nullptr;
    QRadioButton *m_timestampRadio = nullptr;
    QRadioButton *m_cancelRadio = nullptr;
};

#endif // FOLDERPUSHDIALOG_H
