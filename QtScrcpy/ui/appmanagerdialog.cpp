#include "appmanagerdialog.h"

#include <QCheckBox>
#include <QDateTime>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>
#include <QVector>

AppManagerDialog::AppManagerDialog(const QString &serial, QWidget *parent)
    : QDialog(parent)
    , m_serial(serial)
{
    m_adb = new qsc::AdbProcess(this);
    connect(m_adb, &qsc::AdbProcess::adbProcessResult, this, &AppManagerDialog::onAdbResult);

    setupUi();
    setWindowTitle(tr("App Manager - %1").arg(serial));
    resize(720, 560);
}

AppManagerDialog::~AppManagerDialog()
{
    if (m_adb && m_adb->isRuning()) {
        m_adb->kill();
    }
}

void AppManagerDialog::setupUi()
{
    QVBoxLayout *root = new QVBoxLayout(this);

    QHBoxLayout *topBar = new QHBoxLayout();
    m_filterEdit = new QLineEdit(this);
    m_filterEdit->setPlaceholderText(tr("filter package name..."));
    m_showSystemCheck = new QCheckBox(tr("show system apps"), this);
    m_allowDowngradeCheck = new QCheckBox(tr("allow downgrade"), this);
    m_allowDowngradeCheck->setToolTip(tr("Pass -d to adb install, allow installing an older version code"));
    m_refreshBtn = new QPushButton(tr("refresh"), this);
    m_installBtn = new QPushButton(tr("install APK..."), this);
    m_uninstallBtn = new QPushButton(tr("uninstall selected"), this);
    topBar->addWidget(new QLabel(tr("Filter:"), this));
    topBar->addWidget(m_filterEdit, 1);
    topBar->addWidget(m_showSystemCheck);
    topBar->addWidget(m_allowDowngradeCheck);
    topBar->addWidget(m_refreshBtn);
    topBar->addWidget(m_installBtn);
    topBar->addWidget(m_uninstallBtn);
    root->addLayout(topBar);

    m_table = new QTableWidget(0, 2, this);
    m_table->setHorizontalHeaderLabels(QStringList() << tr("Package") << tr("Type"));
    m_table->horizontalHeader()->setStretchLastSection(false);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSortingEnabled(true);
    root->addWidget(m_table, 1);

    m_log = new QPlainTextEdit(this);
    m_log->setReadOnly(true);
    m_log->setMaximumBlockCount(2000);
    m_log->setMinimumHeight(120);
    root->addWidget(m_log, 0);

    QHBoxLayout *bottomBar = new QHBoxLayout();
    m_status = new QLabel(tr("ready"), this);
    m_closeBtn = new QPushButton(tr("close"), this);
    bottomBar->addWidget(m_status, 1);
    bottomBar->addWidget(m_closeBtn);
    root->addLayout(bottomBar);

    connect(m_refreshBtn, &QPushButton::clicked, this, &AppManagerDialog::refreshPackages);
    connect(m_installBtn, &QPushButton::clicked, this, &AppManagerDialog::chooseApk);
    connect(m_uninstallBtn, &QPushButton::clicked, this, &AppManagerDialog::uninstallSelected);
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    connect(m_filterEdit, &QLineEdit::textChanged, this, [this](const QString &) { fillTable(); });
    connect(m_showSystemCheck, &QCheckBox::toggled, this, [this](bool) { refreshPackages(); });
}

void AppManagerDialog::appendLog(const QString &text)
{
    const QString stamp = QDateTime::currentDateTime().toString("HH:mm:ss");
    m_log->appendPlainText(QString("[%1] %2").arg(stamp, text));
}

void AppManagerDialog::setBusy(bool busy, const QString &hint)
{
    m_refreshBtn->setEnabled(!busy);
    m_installBtn->setEnabled(!busy);
    m_uninstallBtn->setEnabled(!busy);
    m_showSystemCheck->setEnabled(!busy);
    m_allowDowngradeCheck->setEnabled(!busy);
    m_closeBtn->setEnabled(!busy);
    m_status->setText(busy ? (hint.isEmpty() ? tr("working...") : hint) : (hint.isEmpty() ? tr("ready") : hint));
}

void AppManagerDialog::fillTable()
{
    const QString filter = m_filterEdit->text().trimmed();
    const bool showSystem = m_showSystemCheck->isChecked();

    m_table->setSortingEnabled(false);
    m_table->setRowCount(0);

    struct Row {
        QString package;
        QString type;
    };
    QVector<Row> rows;
    for (const QString &pkg : m_userPackages) {
        rows.append(Row{pkg, tr("user")});
    }
    if (showSystem) {
        for (const QString &pkg : m_systemPackages) {
            rows.append(Row{pkg, tr("system")});
        }
    }

    for (const Row &row : rows) {
        if (!filter.isEmpty() && !row.package.contains(filter, Qt::CaseInsensitive)) {
            continue;
        }
        const int r = m_table->rowCount();
        m_table->insertRow(r);
        QTableWidgetItem *nameItem = new QTableWidgetItem(row.package);
        nameItem->setData(Qt::UserRole, row.package);
        m_table->setItem(r, 0, nameItem);
        m_table->setItem(r, 1, new QTableWidgetItem(row.type));
    }
    m_table->setSortingEnabled(true);

    m_status->setText(tr("%1 app(s) listed").arg(m_table->rowCount()));
}

void AppManagerDialog::refreshPackages()
{
    if (!m_adb || m_adb->isRuning()) {
        return;
    }
    m_userPackages.clear();
    m_systemPackages.clear();
    m_table->setRowCount(0);
    m_task = TaskListUser;
    setBusy(true, tr("listing user apps..."));
    m_adb->execute(m_serial, QStringList() << "shell" << "pm" << "list" << "packages" << "-3");
}

void AppManagerDialog::requestSystemList()
{
    m_task = TaskListSystem;
    setBusy(true, tr("listing system apps..."));
    m_adb->execute(m_serial, QStringList() << "shell" << "pm" << "list" << "packages" << "-s");
}

QStringList AppManagerDialog::selectedPackages() const
{
    QStringList packages;
    const QList<QTableWidgetItem *> items = m_table->selectedItems();
    for (QTableWidgetItem *item : items) {
        if (item->column() != 0) {
            continue;
        }
        const QString pkg = item->data(Qt::UserRole).toString();
        if (!pkg.isEmpty() && !packages.contains(pkg)) {
            packages << pkg;
        }
    }
    return packages;
}

void AppManagerDialog::uninstallSelected()
{
    const QStringList packages = selectedPackages();
    if (packages.isEmpty()) {
        QMessageBox::information(this, tr("Uninstall"), tr("Select at least one app first."));
        return;
    }
    if (QMessageBox::question(this, tr("Uninstall"),
                              tr("Uninstall %1 app(s) for current user?").arg(packages.size()))
        != QMessageBox::Yes) {
        return;
    }

    m_uninstallQueue = packages;
    m_uninstallOk = 0;
    m_uninstallFail = 0;
    runNextUninstall();
}

void AppManagerDialog::runNextUninstall()
{
    if (m_uninstallQueue.isEmpty()) {
        appendLog(tr("uninstall finished: %1 succeeded, %2 failed").arg(m_uninstallOk).arg(m_uninstallFail));
        setBusy(false);
        refreshPackages();
        return;
    }

    const QString pkg = m_uninstallQueue.takeFirst();
    m_task = TaskUninstall;
    const int total = m_uninstallOk + m_uninstallFail + m_uninstallQueue.size() + 1;
    const int current = m_uninstallOk + m_uninstallFail + 1;
    setBusy(true, tr("uninstalling %1 (%2/%3)...").arg(pkg).arg(current).arg(total));
    // 用 --user 0 卸载当前用户，避免系统应用卸载直接失败
    m_adb->execute(m_serial, QStringList() << "shell" << QString("pm uninstall --user 0 %1").arg(pkg));
}

void AppManagerDialog::chooseApk()
{
    const QStringList files = QFileDialog::getOpenFileNames(this, tr("Select APK"), QString(),
                                                            tr("Android package (*.apk)"));
    if (files.isEmpty()) {
        return;
    }
    m_installQueue = files;
    m_installOk = 0;
    m_installFail = 0;
    runNextInstall();
}

void AppManagerDialog::startInstall()
{
    chooseApk();
}

void AppManagerDialog::runNextInstall()
{
    if (m_installQueue.isEmpty()) {
        appendLog(tr("install finished: %1 succeeded, %2 failed").arg(m_installOk).arg(m_installFail));
        setBusy(false);
        refreshPackages();
        return;
    }

    const QString apk = m_installQueue.takeFirst();
    m_task = TaskInstall;
    const int total = m_installOk + m_installFail + m_installQueue.size() + 1;
    const int current = m_installOk + m_installFail + 1;
    setBusy(true, tr("installing %1 (%2/%3)...").arg(QFileInfo(apk).fileName()).arg(current).arg(total));
    QStringList args;
    args << "install" << "-r";
    if (m_allowDowngradeCheck->isChecked()) {
        args << "-d";
    }
    args << apk;
    m_adb->execute(m_serial, args);
}

void AppManagerDialog::onAdbResult(qsc::AdbProcess::ADB_EXEC_RESULT result)
{
    if (qsc::AdbProcess::AER_SUCCESS_START == result) {
        return;
    }

    const bool ok = (qsc::AdbProcess::AER_SUCCESS_EXEC == result);
    const QString out = m_adb->getStdOut();
    const QString err = m_adb->getErrorOut();

    switch (m_task) {
    case TaskListUser:
        for (const QString &line : out.split('\n')) {
            const QString trimmed = line.trimmed();
            if (trimmed.startsWith("package:")) {
                m_userPackages << trimmed.mid(8).trimmed();
            }
        }
        appendLog(tr("user apps: %1").arg(m_userPackages.size()));
        if (!ok && !err.isEmpty()) {
            appendLog(tr("list user apps error: %1").arg(err));
        }
        if (m_showSystemCheck->isChecked()) {
            requestSystemList();
        } else {
            fillTable();
            setBusy(false);
        }
        break;

    case TaskListSystem:
        for (const QString &line : out.split('\n')) {
            const QString trimmed = line.trimmed();
            if (trimmed.startsWith("package:")) {
                m_systemPackages << trimmed.mid(8).trimmed();
            }
        }
        appendLog(tr("system apps: %1").arg(m_systemPackages.size()));
        if (!ok && !err.isEmpty()) {
            appendLog(tr("list system apps error: %1").arg(err));
        }
        fillTable();
        setBusy(false);
        break;

    case TaskUninstall: {
        const bool success = ok && out.contains("Success", Qt::CaseInsensitive);
        if (success) {
            m_uninstallOk++;
            appendLog(tr("uninstalled: ok"));
        } else {
            m_uninstallFail++;
            appendLog(tr("uninstall failed: %1").arg(err.isEmpty() ? out.trimmed() : err));
        }
        runNextUninstall();
        break;
    }

    case TaskInstall: {
        const bool success = ok && out.contains("Success", Qt::CaseInsensitive);
        if (success) {
            m_installOk++;
            appendLog(tr("installed: ok"));
        } else {
            m_installFail++;
            appendLog(tr("install failed: %1").arg((err.isEmpty() ? out : err).trimmed()));
        }
        runNextInstall();
        break;
    }

    default:
        setBusy(false);
        break;
    }
}
