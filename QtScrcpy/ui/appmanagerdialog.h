#ifndef APPMANAGERDIALOG_H
#define APPMANAGERDIALOG_H

#include <QDialog>
#include <QStringList>

#include "adbprocess.h"

class QLineEdit;
class QTableWidget;
class QCheckBox;
class QPushButton;
class QLabel;
class QPlainTextEdit;

// 应用管理：安装 APK、列出已安装应用、批量卸载
class AppManagerDialog : public QDialog
{
    Q_OBJECT

public:
    explicit AppManagerDialog(const QString &serial, QWidget *parent = nullptr);
    ~AppManagerDialog();

    // 直接弹出 APK 选择框开始安装（供主界面“install APK”快捷入口使用）
    void startInstall();

public slots:
    void refreshPackages();

private slots:
    void onAdbResult(qsc::AdbProcess::ADB_EXEC_RESULT result);
    void uninstallSelected();
    void chooseApk();

private:
    enum Task {
        TaskNone,
        TaskListUser,
        TaskListSystem,
        TaskUninstall,
        TaskInstall,
    };

    void setupUi();
    void setBusy(bool busy, const QString &hint = QString());
    void appendLog(const QString &text);
    void fillTable();
    QStringList selectedPackages() const;
    void requestSystemList();
    void runNextUninstall();
    void runNextInstall();

    QString m_serial;
    Task m_task = TaskNone;
    QStringList m_userPackages;
    QStringList m_systemPackages;
    QStringList m_uninstallQueue;
    QStringList m_installQueue;
    int m_uninstallOk = 0;
    int m_uninstallFail = 0;
    int m_installOk = 0;
    int m_installFail = 0;

    qsc::AdbProcess *m_adb = nullptr;
    QLineEdit *m_filterEdit = nullptr;
    QCheckBox *m_showSystemCheck = nullptr;
    QCheckBox *m_allowDowngradeCheck = nullptr;
    QTableWidget *m_table = nullptr;
    QPlainTextEdit *m_log = nullptr;
    QLabel *m_status = nullptr;
    QPushButton *m_refreshBtn = nullptr;
    QPushButton *m_uninstallBtn = nullptr;
    QPushButton *m_installBtn = nullptr;
    QPushButton *m_closeBtn = nullptr;
};

#endif // APPMANAGERDIALOG_H
