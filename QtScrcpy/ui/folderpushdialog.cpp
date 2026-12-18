#include "folderpushdialog.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QTimer>
#include <QVBoxLayout>

#include "config.h"

FolderPushDialog::FolderPushDialog(const QString &serial, Mode mode, QWidget *parent)
    : QDialog(parent)
    , m_serial(serial)
    , m_mode(mode)
{
    m_adb = new qsc::AdbProcess(this);
    connect(m_adb, &qsc::AdbProcess::adbProcessResult, this, &FolderPushDialog::onAdbResult);

    m_probe = new qsc::AdbProcess(this);
    connect(m_probe, &qsc::AdbProcess::adbProcessResult, this, &FolderPushDialog::onProbeResult);

    m_pollTimer = new QTimer(this);
    m_pollTimer->setInterval(1000);
    connect(m_pollTimer, &QTimer::timeout, this, &FolderPushDialog::pollProgress);

    setupUi();
    if (FileMode == m_mode) {
        setWindowTitle(tr("Push File - %1").arg(serial));
        resize(700, 480);
    } else {
        setWindowTitle(tr("Push Folder - %1").arg(serial));
        resize(700, 540);
    }
}

FolderPushDialog::~FolderPushDialog()
{
    if (m_adb && m_adb->isRuning()) {
        m_adb->kill();
    }
    if (m_probe && m_probe->isRuning()) {
        m_probe->kill();
    }
}

void FolderPushDialog::setupUi()
{
    QVBoxLayout *root = new QVBoxLayout(this);

    QFormLayout *form = new QFormLayout();
    QHBoxLayout *localRow = new QHBoxLayout();
    m_localEdit = new QLineEdit(this);
    m_localEdit->setPlaceholderText(FileMode == m_mode ? tr("local file to push")
                                                      : tr("local folder to push"));
    m_browseBtn = new QPushButton(tr("browse..."), this);
    localRow->addWidget(m_localEdit, 1);
    localRow->addWidget(m_browseBtn);
    form->addRow(FileMode == m_mode ? tr("Local file:") : tr("Local folder:"), localRow);

    m_remoteEdit = new QLineEdit(this);
    m_remoteEdit->setPlaceholderText("/sdcard/Download/");
    const QString defaultRemote = Config::getInstance().getPushFilePath();
    m_remoteEdit->setText(defaultRemote.isEmpty() ? QString("/sdcard/Download/") : defaultRemote);
    form->addRow(FileMode == m_mode ? tr("Remote dir:") : tr("Remote parent dir:"), m_remoteEdit);
    root->addLayout(form);

    QGroupBox *policyBox = new QGroupBox(FileMode == m_mode ? tr("If the remote file already exists")
                                                           : tr("If the remote folder already exists"),
                                         this);
    QHBoxLayout *policyLayout = new QHBoxLayout(policyBox);
    m_mergeRadio = new QRadioButton(FileMode == m_mode ? tr("overwrite") : tr("merge"), policyBox);
    m_timestampRadio = new QRadioButton(tr("rename old with timestamp"), policyBox);
    m_cancelRadio = new QRadioButton(tr("cancel"), policyBox);
    m_mergeRadio->setChecked(true);
    m_mergeRadio->setToolTip(FileMode == m_mode
                                 ? tr("Overwrite the existing remote file with the same name")
                                 : tr("Write into the existing folder, same-name files are overwritten"));
    m_timestampRadio->setToolTip(FileMode == m_mode
                                     ? tr("Rename the existing remote file to name_yyyyMMdd_HHmmss, then push")
                                     : tr("Rename the existing remote folder to name_yyyyMMdd_HHmmss, then push"));
    m_cancelRadio->setToolTip(FileMode == m_mode ? tr("Stop when the remote file already exists")
                                                 : tr("Stop when the remote folder already exists"));
    policyLayout->addWidget(m_mergeRadio);
    policyLayout->addWidget(m_timestampRadio);
    policyLayout->addWidget(m_cancelRadio);
    root->addWidget(policyBox);

    m_bar = new QProgressBar(this);
    m_bar->setRange(0, 1000);
    m_bar->setValue(0);
    m_bar->setFormat(tr("%p%"));
    root->addWidget(m_bar);

    m_status = new QLabel(tr("ready"), this);
    m_status->setWordWrap(true);
    root->addWidget(m_status);

    m_log = new QPlainTextEdit(this);
    m_log->setReadOnly(true);
    m_log->setMaximumBlockCount(3000);
    root->addWidget(m_log, 1);

    QHBoxLayout *btnRow = new QHBoxLayout();
    m_startBtn = new QPushButton(tr("start push"), this);
    m_cancelBtn = new QPushButton(tr("cancel"), this);
    m_cancelBtn->setEnabled(false);
    QPushButton *closeBtn = new QPushButton(tr("close"), this);
    btnRow->addStretch(1);
    btnRow->addWidget(m_startBtn);
    btnRow->addWidget(m_cancelBtn);
    btnRow->addWidget(closeBtn);
    root->addLayout(btnRow);

    connect(m_browseBtn, &QPushButton::clicked, this, &FolderPushDialog::browseLocal);
    connect(m_startBtn, &QPushButton::clicked, this, &FolderPushDialog::startPush);
    connect(m_cancelBtn, &QPushButton::clicked, this, &FolderPushDialog::cancelPush);
    connect(closeBtn, &QPushButton::clicked, this, [this]() {
        if (m_adb && m_adb->isRuning()) {
            if (QMessageBox::question(this, tr("Close"), tr("A transfer is running. Stop it and close?"))
                != QMessageBox::Yes) {
                return;
            }
            m_cancelled = true;
            m_pollTimer->stop();
            m_adb->kill();
        }
        reject();
    });
}

void FolderPushDialog::appendLog(const QString &text)
{
    m_log->appendPlainText(QString("[%1] %2").arg(QDateTime::currentDateTime().toString("HH:mm:ss"), text));
}

void FolderPushDialog::setBusy(bool busy, const QString &hint)
{
    m_localEdit->setEnabled(!busy);
    m_remoteEdit->setEnabled(!busy);
    m_browseBtn->setEnabled(!busy);
    m_startBtn->setEnabled(!busy);
    m_mergeRadio->setEnabled(!busy);
    m_timestampRadio->setEnabled(!busy);
    m_cancelRadio->setEnabled(!busy);
    m_cancelBtn->setEnabled(busy);
    if (!hint.isEmpty()) {
        m_status->setText(hint);
    }
}

void FolderPushDialog::resetTransferState()
{
    m_stage = StageIdle;
    m_cancelled = false;
    m_files.clear();
    m_totalBytes = 0;
    m_bytesDone = 0;
    m_fileIndex = 0;
    m_curFileRemoteBytes = 0;
    m_bar->setValue(0);
    m_pollTimer->stop();
}

void FolderPushDialog::browseLocal()
{
    if (FileMode == m_mode) {
        const QString file = QFileDialog::getOpenFileName(this, tr("Select file to push"), m_localEdit->text());
        if (!file.isEmpty()) {
            m_localEdit->setText(QDir::toNativeSeparators(file));
        }
        return;
    }
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Select folder to push"), m_localEdit->text());
    if (!dir.isEmpty()) {
        m_localEdit->setText(QDir::toNativeSeparators(dir));
    }
}

FolderPushDialog::ConflictPolicy FolderPushDialog::conflictPolicy() const
{
    if (m_timestampRadio->isChecked()) {
        return ConflictTimestamp;
    }
    if (m_cancelRadio->isChecked()) {
        return ConflictCancel;
    }
    return ConflictMerge;
}

QString FolderPushDialog::normalizeRemoteBase(const QString &text) const
{
    QString path = text.trimmed();
    path.replace('\\', '/');
    if (path.isEmpty()) {
        path = "/sdcard/";
    }
    if (!path.endsWith('/')) {
        path += '/';
    }
    return path;
}

QString FolderPushDialog::humanSize(qint64 bytes)
{
    if (bytes < 1024) {
        return QString("%1 B").arg(bytes);
    }
    if (bytes < 1024 * 1024) {
        return QString("%1 KB").arg(bytes / 1024.0, 0, 'f', 1);
    }
    if (bytes < 1024LL * 1024 * 1024) {
        return QString("%1 MB").arg(bytes / (1024.0 * 1024.0), 0, 'f', 1);
    }
    return QString("%1 GB").arg(bytes / (1024.0 * 1024.0 * 1024.0), 0, 'f', 2);
}

// 遍历本地目录（或单文件），生成逐文件任务（adb push 会自动创建多级父目录）
bool FolderPushDialog::buildFileList(QString *error)
{
    m_files.clear();
    m_totalBytes = 0;

    if (FileMode == m_mode) {
        const QFileInfo info(m_localDir);
        FileTask task;
        task.localPath = QDir::toNativeSeparators(info.absoluteFilePath());
        task.relPath = info.fileName();
        task.size = info.size();
        task.remotePath = m_remoteDir;
        m_files.append(task);
        m_totalBytes += task.size;
        return true;
    }

    const QDir baseDir(m_localDir);
    QDirIterator it(m_localDir, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        const QFileInfo info = it.fileInfo();
        FileTask task;
        task.localPath = QDir::toNativeSeparators(info.absoluteFilePath());
        task.relPath = baseDir.relativeFilePath(info.absoluteFilePath());
        task.relPath.replace('\\', '/');
        task.size = info.size();
        m_files.append(task);
        m_totalBytes += task.size;
    }

    if (m_files.isEmpty()) {
        if (error) {
            *error = tr("the selected folder contains no file");
        }
        return false;
    }

    for (FileTask &task : m_files) {
        task.remotePath = m_remoteDir + '/' + task.relPath;
    }
    return true;
}

void FolderPushDialog::startPush()
{
    if (!m_adb || m_adb->isRuning()) {
        return;
    }
    resetTransferState();
    m_log->clear();

    const QString local = QDir::fromNativeSeparators(m_localEdit->text().trimmed());
    if (local.isEmpty()) {
        QMessageBox::warning(this, tr("Push"), FileMode == m_mode ? tr("Select a local file first.")
                                                                  : tr("Select a local folder first."));
        return;
    }
    const QFileInfo localInfo(local);
    if (FileMode == m_mode) {
        if (!localInfo.exists() || !localInfo.isFile()) {
            QMessageBox::warning(this, tr("Push file"), tr("Local file does not exist."));
            return;
        }
    } else if (!localInfo.exists() || !localInfo.isDir()) {
        QMessageBox::warning(this, tr("Push folder"), tr("Local folder does not exist."));
        return;
    }

    m_localDir = QDir::toNativeSeparators(localInfo.absoluteFilePath());
    m_remoteBase = normalizeRemoteBase(m_remoteEdit->text());
    // 单文件时是落地的远端文件路径，文件夹时是远端目标目录
    m_remoteDir = m_remoteBase + localInfo.fileName();

    QString error;
    if (!buildFileList(&error)) {
        QMessageBox::warning(this, tr("Push"), error);
        return;
    }

    appendLog(tr("local: %1").arg(m_localDir));
    appendLog(tr("remote target: %1").arg(m_remoteDir));
    appendLog(tr("total: %1 file(s), %2").arg(m_files.size()).arg(humanSize(m_totalBytes)));

    checkRemoteDir();
}

void FolderPushDialog::checkRemoteDir()
{
    m_stage = StageCheckDir;
    setBusy(true, FileMode == m_mode ? tr("checking remote file...") : tr("checking remote folder..."));
    // 单参数 shell 命令，避免引号被拆开；文件用 -e，文件夹用 -d
    const QString testArg = (FileMode == m_mode) ? "-e" : "-d";
    m_adb->execute(m_serial, QStringList() << "shell"
                                           << QString("test %1 '%2' && echo __EXIST__").arg(testArg, m_remoteDir));
}

void FolderPushDialog::beginRename()
{
    m_stage = StageRename;
    const QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    const QString backup = QString("%1_%2").arg(m_remoteDir, stamp);
    appendLog(FileMode == m_mode ? tr("existing file renamed to: %1").arg(backup)
                                 : tr("existing folder renamed to: %1").arg(backup));
    setBusy(true, FileMode == m_mode ? tr("renaming existing remote file...")
                                     : tr("renaming existing remote folder..."));
    m_adb->execute(m_serial, QStringList() << "shell" << QString("mv '%1' '%2'").arg(m_remoteDir, backup));
}

void FolderPushDialog::beginPush()
{
    m_stage = StagePush;
    m_bytesDone = 0;
    m_fileIndex = 0;
    m_curFileRemoteBytes = 0;
    m_bar->setValue(0);
    setBusy(true, tr("pushing..."));
    pushNextFile();
}

void FolderPushDialog::pushNextFile()
{
    if (m_cancelled) {
        finishPush(false);
        return;
    }
    if (m_fileIndex >= m_files.size()) {
        finishPush(true);
        return;
    }

    const FileTask &task = m_files.at(m_fileIndex);
    m_curFileRemoteBytes = 0;
    m_status->setText(tr("pushing %1/%2  %3  (%4)")
                          .arg(m_fileIndex + 1)
                          .arg(m_files.size())
                          .arg(task.relPath)
                          .arg(humanSize(task.size)));
    m_pollTimer->start();
    m_adb->execute(m_serial, QStringList() << "push" << task.localPath << task.remotePath);
}

void FolderPushDialog::updateProgressBar()
{
    if (m_totalBytes <= 0) {
        return;
    }
    const qint64 done = m_bytesDone + qMin(m_curFileRemoteBytes, m_files.at(qMin(m_fileIndex, m_files.size() - 1)).size);
    const qint64 clamped = qBound<qint64>(0, done, m_totalBytes);
    m_bar->setValue(int(clamped * 1000 / m_totalBytes));
}

void FolderPushDialog::pollProgress()
{
    if (StagePush != m_stage || m_cancelled) {
        return;
    }
    if (m_fileIndex >= m_files.size()) {
        return;
    }
    if (m_probe->isRuning()) {
        // 探测超时保护：stat 命令超过 5 秒仍未返回则强杀，避免进度永久停滞
        if (m_probeElapsed.isValid() && m_probeElapsed.elapsed() > 5000) {
            m_probe->kill();
            m_probeElapsed.invalidate();
        }
        return;  // 上一次探测还没回来
    }
    const QString remote = m_files.at(m_fileIndex).remotePath;
    m_probe->execute(m_serial, QStringList() << "shell" << QString("stat -c %s '%1' 2>/dev/null").arg(remote));
    m_probeElapsed.restart();
}

void FolderPushDialog::onProbeResult(qsc::AdbProcess::ADB_EXEC_RESULT result)
{
    if (qsc::AdbProcess::AER_SUCCESS_EXEC != result) {
        return;
    }
    if (StagePush != m_stage || m_fileIndex >= m_files.size()) {
        return;
    }
    bool ok = false;
    const qint64 size = m_probe->getStdOut().trimmed().toLongLong(&ok);
    if (!ok) {
        return;
    }
    m_curFileRemoteBytes = qMax(m_curFileRemoteBytes, size);
    updateProgressBar();
}

void FolderPushDialog::cancelPush()
{
    if (!m_adb || !m_adb->isRuning()) {
        return;
    }
    m_cancelled = true;
    appendLog(tr("cancel requested"));
    m_status->setText(tr("cancelling..."));
    m_pollTimer->stop();
    m_adb->kill();
}

void FolderPushDialog::finishPush(bool ok, const QString &hint)
{
    m_pollTimer->stop();
    m_stage = StageIdle;
    m_cancelBtn->setEnabled(false);

    if (ok) {
        m_bar->setValue(1000);
        appendLog(tr("finished: %1 file(s), %2").arg(m_files.size()).arg(humanSize(m_totalBytes)));
        setBusy(false, hint.isEmpty() ? tr("finished: %1 file(s), %2").arg(m_files.size()).arg(humanSize(m_totalBytes))
                                      : hint);
    } else if (m_cancelled) {
        appendLog(tr("cancelled after %1/%2 file(s)").arg(m_fileIndex).arg(m_files.size()));
        setBusy(false, tr("cancelled: %1/%2 file(s) transferred").arg(m_fileIndex).arg(m_files.size()));
    } else {
        appendLog(tr("push failed at %1/%2: %3")
                      .arg(m_fileIndex + 1)
                      .arg(m_files.size())
                      .arg(hint.isEmpty() ? m_adb->getErrorOut().trimmed() : hint));
        setBusy(false, tr("push failed"));
    }
}

void FolderPushDialog::onAdbResult(qsc::AdbProcess::ADB_EXEC_RESULT result)
{
    if (qsc::AdbProcess::AER_SUCCESS_START == result) {
        return;
    }
    if (StageIdle == m_stage) {
        return;  // kill() 可能带来重复的结果回调，避免重复收尾
    }
    const bool ok = (qsc::AdbProcess::AER_SUCCESS_EXEC == result);
    const QString out = m_adb->getStdOut();
    const QString err = m_adb->getErrorOut();

    if (m_cancelled) {
        finishPush(false);
        return;
    }

    switch (m_stage) {
    case StageCheckDir: {
        const bool exists = out.contains("__EXIST__");
        if (!exists) {
            beginPush();
            return;
        }
        switch (conflictPolicy()) {
        case ConflictMerge:
            appendLog(FileMode == m_mode ? tr("remote file exists, overwriting") : tr("remote folder exists, merging"));
            beginPush();
            break;
        case ConflictTimestamp:
            beginRename();
            break;
        case ConflictCancel:
            appendLog(FileMode == m_mode ? tr("remote file exists, cancelled by policy")
                                         : tr("remote folder exists, cancelled by policy"));
            setBusy(false, FileMode == m_mode ? tr("remote file exists, cancelled")
                                              : tr("remote folder exists, cancelled"));
            m_stage = StageIdle;
            break;
        }
        break;
    }

    case StageRename:
        if (ok) {
            appendLog(tr("rename done"));
            beginPush();
        } else {
            appendLog(tr("rename failed: %1").arg(err.isEmpty() ? out.trimmed() : err));
            setBusy(false, tr("rename failed"));
            m_stage = StageIdle;
        }
        break;

    case StagePush: {
        if (!ok) {
            appendLog(tr("adb: %1").arg(err.isEmpty() ? out.trimmed() : err));
            finishPush(false, err.trimmed());
            break;
        }
        const FileTask &task = m_files.at(m_fileIndex);
        m_bytesDone += task.size;
        m_curFileRemoteBytes = task.size;
        m_fileIndex++;
        updateProgressBar();
        if (!err.isEmpty()) {
            appendLog(tr("adb: %1").arg(err.trimmed()));
        }
        pushNextFile();
        break;
    }

    default:
        setBusy(false);
        break;
    }
}
