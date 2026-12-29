#include "headers/MainWindow.h"

#include "headers/RunnerProcess.h"
#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QStyleHints>
#ifdef Q_OS_LINUX
#include <QSslCertificate>
#include <QSslConfiguration>
#endif

#include "headers/GameModel.h"
#include <QPushButton>
#include <QBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QStandardPaths>
#include <QTableView>
#include <QTimer>
#include <QUrl>
#include <QNetworkReply>
#include <QTabWidget>
#include <QComboBox>
#include <QMessageBox>
#include <QDialog>
#include <QTimeEdit>
#include <QItemSelectionModel>
#include <QFileDialog>
#include <QSettings>

#include "headers/ButtonDelegate.h"

static const QUrl kDetectableUrl("https://discord.com/api/v10/applications/detectable");

static bool saveJson(const QString& path, const QByteArray& data) {
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit();
}

MainWindow::MainWindow(QWidget* parent, bool refreshOnStartup) : QMainWindow(parent) {
    m_darkMode = isSystemDarkMode();

    setupUi();
    loadFromCacheIfAvailable();

    if (refreshOnStartup)
        fetchDetectable();

    loadCustomApps();

    m_updateTimer = new QTimer(this);

    connect(m_updateTimer, &QTimer::timeout, this, [this]() {
        tickCountdowns();
        updateRunningAppsView();
    });

    m_updateTimer->start(1000);
}

MainWindow::~MainWindow() {
    m_updateTimer->stop();
    // waitForFinished can emit finished synchronously. Iterate over a snapshot of keys.
    const auto keys = m_runningProcesses.keys();
    for (const auto& key : keys)
        stopProcess(key);
}

auto MainWindow::GamesBrowserTab() -> void {
    m_gamesTab = new QWidget();
    m_gamesLayout = new QVBoxLayout(m_gamesTab);
    m_gamesLayout->setContentsMargins(10, 10, 10, 10);
    m_gamesLayout->setSpacing(10);

    m_searchRow = new QHBoxLayout();
    m_searchRow->setSpacing(10);

    m_searchLabel = new QLabel("Search:");
    m_searchLabel->setObjectName("searchLabel");

    m_search = new QLineEdit();
    m_search->setPlaceholderText("Search games by name...");
    m_search->setObjectName("searchBox");

    m_refreshBtn = new QPushButton("Refresh");
    m_refreshBtn->setObjectName("refreshBtn");

    m_searchRow->addWidget(m_searchLabel);
    m_searchRow->addWidget(m_search, 1);

#ifdef Q_OS_LINUX
    m_includeWindows = new QCheckBox("Include Windows names");
    m_includeWindows->setObjectName("includeWindows");
    m_includeWindows->setChecked(true);
    m_includeWindows->setToolTip(
        "Use Windows filenames only for games with no Linux entry. "
        "The runner is always a native Linux program. Detection may vary.");
    m_searchRow->addWidget(m_includeWindows);
    connect(m_includeWindows, &QCheckBox::toggled, this, &MainWindow::rebuildGameList);
#endif

    m_searchRow->addWidget(m_refreshBtn);
    m_gamesLayout->addLayout(m_searchRow);

    m_model = new GameModel(this);
    m_proxy = new QSortFilterProxyModel(this);
    m_proxy->setSourceModel(m_model);
    m_proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_proxy->setFilterKeyColumn(GameModel::Name);

    m_table = new QTableView();
    m_table->setObjectName("gamesTable");
    m_table->setModel(m_proxy);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);

    m_gamesLayout->addWidget(m_table, 1);

    delegate = new ButtonDelegate(m_table);
    m_table->setItemDelegateForColumn(GameModel::StartButton, delegate);
    connect(delegate, &ButtonDelegate::startClicked, this, &MainWindow::onStartFromRow);

    QTimer::singleShot(0, this, [this] { configureGamesTableColumns(); });

    m_tabWidget->addTab(m_gamesTab, "Games Browser");
}

auto MainWindow::RunningAppsTab() -> void {
    m_runningTab = new QWidget();
    m_runningLayout = new QVBoxLayout(m_runningTab);
    m_runningLayout->setContentsMargins(10, 10, 10, 10);
    m_runningLayout->setSpacing(10);

    m_runningHeader = new QLabel("Currently Running Applications");
    m_runningHeader->setObjectName("runningHeader");
    m_runningLayout->addWidget(m_runningHeader);

    m_runningAppsTable = new QTableView();
    m_runningAppsTable->setObjectName("runningAppsTable");
    m_runningAppsModel = new QStandardItemModel(0, 5, this);
    m_runningAppsModel->setHorizontalHeaderLabels({"Game", "Executable", "Process ID", "Timer", "Action"});
    m_runningAppsTable->setModel(m_runningAppsModel);
    m_runningAppsTable->horizontalHeader()->setStretchLastSection(false);
    m_runningAppsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_runningAppsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_runningAppsTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_runningAppsTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_runningAppsTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_runningAppsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_runningAppsTable->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_runningAppsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_runningAppsTable->setAlternatingRowColors(true);

    runningDelegate = new ButtonDelegate(m_runningAppsTable);
    m_runningAppsTable->setItemDelegateForColumn(4, runningDelegate);
    connect(runningDelegate, &ButtonDelegate::stopClicked, this, &MainWindow::onStopFromRunningTab);

    m_runningLayout->addWidget(m_runningAppsTable, 1);

    m_runningBtnRow = new QHBoxLayout();
    m_runningBtnRow->setSpacing(10);

    m_setTimerBtn = new QPushButton("Set Timer");
    m_setTimerBtn->setObjectName("setTimerBtn");
    m_setTimerBtn->setCursor(QCursor(Qt::PointingHandCursor));
    connect(m_setTimerBtn, &QPushButton::clicked, this, &MainWindow::onSetTimer);

    m_stopAllBtn = new QPushButton("Stop All");
    m_stopAllBtn->setObjectName("stopAllBtn");
    m_stopAllBtn->setCursor(QCursor(Qt::PointingHandCursor));
    connect(m_stopAllBtn, &QPushButton::clicked, this, &MainWindow::onStopAll);

    m_runningBtnRow->addWidget(m_setTimerBtn);
    m_runningBtnRow->addStretch();
    m_runningBtnRow->addWidget(m_stopAllBtn);
    m_runningLayout->addLayout(m_runningBtnRow);

    m_tabWidget->addTab(m_runningTab, "Running Apps (0)");
}

auto MainWindow::setupUi() -> void {
    m_central = new QWidget(this);
    setCentralWidget(m_central);

    m_mainLayout = new QVBoxLayout(m_central);
    m_mainLayout->setContentsMargins(10, 10, 10, 10);
    m_mainLayout->setSpacing(10);

    // Top bar
    m_topBar = new QHBoxLayout();
    m_topBar->setSpacing(10);
    m_mainLayout->addLayout(m_topBar);

    m_titleLabel = new QLabel("Quest Completer - for Discord");
    m_titleLabel->setObjectName("appTitle");
    m_topBar->addWidget(m_titleLabel);

    m_topBar->addStretch();

    m_tabWidget = new QTabWidget();

    GamesBrowserTab();
    RunningAppsTab();
    CustomAppsTab();

    m_mainLayout->addWidget(m_tabWidget, 1);

    m_status = new QLabel("Ready.");
    m_status->setTextFormat(Qt::PlainText);
    m_status->setWordWrap(true);
    m_mainLayout->addWidget(m_status);

    connect(m_refreshBtn, &QPushButton::clicked, this, &MainWindow::fetchDetectable);
    connect(m_search, &QLineEdit::textChanged, m_proxy, &QSortFilterProxyModel::setFilterFixedString);

    resize(1000, 700);
    setWindowTitle("DCQuestCompleter");

    m_refreshBtn->setObjectName("refreshBtn");
    m_customBrowseBtn->setObjectName("customBrowseBtn");
    m_customAddBtn->setObjectName("customAddBtn");
    m_setTimerBtn->setObjectName("setTimerBtn");
    m_stopAllBtn->setObjectName("stopAllBtn");
    m_status->setObjectName("statusLabel");
    m_runningAppsTable->setObjectName("runningAppsTable");
    m_customTab->setObjectName("customFormGroup");

    applyTheme();
}

auto MainWindow::CustomAppsTab() -> void {
    m_customTab = new QWidget();
    m_customLayout = new QVBoxLayout(m_customTab);
    m_customLayout->setContentsMargins(10, 10, 10, 10);
    m_customLayout->setSpacing(10);

    // Header
    m_hdr = new QLabel("Custom Applications");
    m_hdr->setObjectName("firstTabName");
    m_customLayout->addWidget(m_hdr);

    m_sub_hdr = new QLabel(
        "Add a custom app by name, target folder, and desired exe filename. "
        "When you click Launch, runner.exe will be copied into that folder "
        "under the given name (the folder will be created if it doesn't exist)."
        );
    m_sub_hdr->setWordWrap(true);
    m_sub_hdr->setObjectName("subTabName");
    m_customLayout->addWidget(m_sub_hdr);

    m_formGroup = new QWidget();
    m_formGroup->setObjectName("customFormGroup");
    m_formLayout = new QVBoxLayout(m_formGroup);
    m_formLayout->setContentsMargins(12, 12, 12, 12);
    m_formLayout->setSpacing(8);

    // Row 1 – App name
    m_nameRow = new QHBoxLayout();
    m_nameLabel = new QLabel("App Name:");
    m_nameLabel->setObjectName("nameLabel");
    m_customNameEdit = new QLineEdit();
    m_customNameEdit->setPlaceholderText("e.g. My Game");
    m_customNameEdit->setObjectName("customNameEdit");
    m_nameRow->addWidget(m_nameLabel);
    m_nameRow->addWidget(m_customNameEdit, 1);
    m_formLayout->addLayout(m_nameRow);

    // Row 2 – Folder path
    m_pathRow = new QHBoxLayout();
    m_pathLabel = new QLabel("Folder Path:");
    m_pathLabel->setObjectName("pathLabel");
    m_customPathEdit = new QLineEdit();
    m_customPathEdit->setPlaceholderText(QDir::toNativeSeparators(QDir::home().filePath("Games/My Game")));
    m_customPathEdit->setObjectName("customPathEdit");
    m_customBrowseBtn = new QPushButton("Browse…");
    m_customBrowseBtn->setObjectName("customBrowseBtn");
    m_customBrowseBtn->setFixedWidth(100);
    connect(m_customBrowseBtn, &QPushButton::clicked, this, &MainWindow::onCustomBrowse);
    m_pathRow->addWidget(m_pathLabel);
    m_pathRow->addWidget(m_customPathEdit, 1);
    m_pathRow->addWidget(m_customBrowseBtn);
    m_formLayout->addLayout(m_pathRow);

    // Row 3 – Exe name
    m_exeRow = new QHBoxLayout();
    m_exeLabel = new QLabel("Executable Name:");
    m_exeLabel->setObjectName("exeLabel");
    const int labelWidth = qMax(110, m_exeLabel->sizeHint().width() + 8);
    m_nameLabel->setFixedWidth(labelWidth);
    m_pathLabel->setFixedWidth(labelWidth);
    m_exeLabel->setFixedWidth(labelWidth);
    m_customExeEdit = new QLineEdit();

#ifdef Q_OS_WIN
    m_customExeEdit->setPlaceholderText("game.exe");
#else
    m_customExeEdit->setPlaceholderText("my-game");
#endif

    m_customExeEdit->setObjectName("customExeEdit");
    m_exeRow->addWidget(m_exeLabel);
    m_exeRow->addWidget(m_customExeEdit, 1);
    m_formLayout->addLayout(m_exeRow);

    // Row 3 – Add button
    m_addRow = new QHBoxLayout();
    m_addRow->addStretch();
    m_customAddBtn = new QPushButton("＋  Add Application");
    m_customAddBtn->setObjectName("customAddBtn");
    m_customAddBtn->setMinimumWidth(160);
    connect(m_customAddBtn, &QPushButton::clicked, this, &MainWindow::onCustomAdd);
    m_addRow->addWidget(m_customAddBtn);
    m_formLayout->addLayout(m_addRow);

    m_customLayout->addWidget(m_formGroup);

    // Saved custom apps table
    m_customAppsTable = new QTableView();
    m_customAppsTable->setObjectName("customAppsTable");
    m_customAppsModel = new QStandardItemModel(0, 5, this);
    m_customAppsModel->setHorizontalHeaderLabels({"Name", "Folder", "Executable", "Launch", "Remove"});
    m_customAppsTable->setModel(m_customAppsModel);
    m_customAppsTable->horizontalHeader()->setStretchLastSection(false);
    m_customAppsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_customAppsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_customAppsTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_customAppsTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_customAppsTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_customAppsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_customAppsTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_customAppsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_customAppsTable->setAlternatingRowColors(true);

    // "Launch" column delegate
    m_customLaunchDelegate = new ButtonDelegate(m_customAppsTable);
    m_customAppsTable->setItemDelegateForColumn(3, m_customLaunchDelegate);
    connect(m_customLaunchDelegate, &ButtonDelegate::startClicked,
            this, &MainWindow::onCustomLaunch);

    // "Remove" column delegate
    m_customRemoveDelegate = new ButtonDelegate(m_customAppsTable);
    m_customAppsTable->setItemDelegateForColumn(4, m_customRemoveDelegate);
    connect(m_customRemoveDelegate, &ButtonDelegate::stopClicked,
            this, &MainWindow::onCustomRemove);

    m_customLayout->addWidget(m_customAppsTable, 1);

    m_tabWidget->addTab(m_customTab, "Custom Apps");
}

auto MainWindow::customAppsSettingsPath() -> QString {
    auto base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);

    if (base.isEmpty())
        base = QDir::homePath() + "/.dcquestcompleter_cache";

    return QDir(base).filePath("custom_apps.json");
}

auto MainWindow::loadCustomApps() -> void {
    QFile f(customAppsSettingsPath());
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return;

    const auto doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isArray()) return;

    m_customApps.clear();

    for (const auto& v : doc.array()) {
        const auto obj = v.toObject();
        CustomAppEntry e;
        e.name = obj["name"].toString();
        e.folderPath = obj["folderPath"].toString();
        e.exeName = RunnerProcess::executableName(obj["exeName"].toString(), true);
        if (!e.name.isEmpty() && QDir::isAbsolutePath(e.folderPath) && !e.exeName.isEmpty())
            m_customApps.append(e);
    }

    refreshCustomAppsTable();
}

auto MainWindow::saveCustomApps() const -> bool {
    QJsonArray arr;
    for (const auto&[name, folderPath, exeName] : m_customApps) {
        QJsonObject obj;
        obj["name"] = name;
        obj["folderPath"] = folderPath;
        obj["exeName"] = exeName;
        arr.append(obj);
    }

    return saveJson(customAppsSettingsPath(), QJsonDocument(arr).toJson());
}

auto MainWindow::refreshCustomAppsTable() -> void {
    m_customAppsModel->removeRows(0, m_customAppsModel->rowCount());

    for (int i = 0; i < m_customApps.size(); ++i) {
        const auto&[name, folderPath, exeName] = m_customApps[i];

        m_nameItem = new QStandardItem(name);

        m_folderItem = new QStandardItem(folderPath);
        m_folderItem->setToolTip(folderPath);

        m_exeItem = new QStandardItem(exeName);

        m_launchItem = new QStandardItem("Launch");
        m_launchItem->setData("Launch", Qt::UserRole);

        m_removeItem = new QStandardItem("Remove");
        m_removeItem->setData("Stop", Qt::UserRole);

        m_customAppsModel->setItem(i, 0, m_nameItem);
        m_customAppsModel->setItem(i, 1, m_folderItem);
        m_customAppsModel->setItem(i, 2, m_exeItem);
        m_customAppsModel->setItem(i, 3, m_launchItem);
        m_customAppsModel->setItem(i, 4, m_removeItem);
    }
}

auto MainWindow::onCustomBrowse() -> void {
    const QString dir = QFileDialog::getExistingDirectory(
        this,
        "Select Game Folder",
        QDir::homePath(),
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks
    );
    if (dir.isEmpty()) return;

    m_customPathEdit->setText(QDir::toNativeSeparators(dir));
}

auto MainWindow::onCustomAdd() -> void {
    const QString name = m_customNameEdit->text().trimmed();
    QString folderPath = QDir::fromNativeSeparators(m_customPathEdit->text().trimmed());
#ifdef Q_OS_LINUX
    if (folderPath.startsWith("~/") || folderPath == "~")
        folderPath.replace(0, 1, QDir::homePath());
#endif
    const auto exeName = RunnerProcess::executableName(m_customExeEdit->text(), true);

    if (name.isEmpty()) {
        QMessageBox::warning(this, "Missing Name", "Please enter an app name.");
        m_customNameEdit->setFocus();
        return;
    }
    if (!QDir::isAbsolutePath(folderPath)) {
        QMessageBox::warning(this, "Invalid Folder", "Choose a folder or enter its full path.");
        m_customPathEdit->setFocus();
        return;
    }
    folderPath = QDir::cleanPath(folderPath);
    if (exeName.isEmpty()) {
        QMessageBox::warning(this, "Invalid Filename", "Enter a filename of desired executable without path.");
        m_customExeEdit->setFocus();
        return;
    }

    for (const auto& e : m_customApps) {
        if (e.folderPath == folderPath && e.exeName == exeName) {
            QMessageBox::information(this, "Duplicate",
                "An entry already exists for that folder and exe name.");
            return;
        }
    }

    CustomAppEntry entry;
    entry.name = name;
    entry.folderPath = folderPath;
    entry.exeName = exeName;
    m_customApps.append(entry);

    if (!saveCustomApps()) {
        m_customApps.removeLast();
        QMessageBox::warning(this, "Save Failed", "Could not save " + customAppsSettingsPath());
        return;
    }

    refreshCustomAppsTable();

    m_customNameEdit->clear();
    m_customPathEdit->clear();
    m_customExeEdit->clear();
    m_status->setText(QString("Custom app '%1' added. Click Launch to start it.").arg(name));
}

auto MainWindow::onCustomLaunch(const QModelIndex& index) -> void {
    if (!index.isValid() || index.row() >= m_customApps.size()) return;

    const auto [name, folderPath, exeName] = m_customApps.at(index.row());
    if (!QDir(folderPath).exists()) {
        if (QMessageBox::question(this, "Create Folder?",
                QString("Create the folder %1?").arg(folderPath),
                QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
            return;

        if (!QDir().mkpath(folderPath)) {
            QMessageBox::critical(this, "Error", "Could not create " + folderPath);
            return;
        }
    }

    launch("custom::" + QDir(folderPath).filePath(exeName), name, exeName, folderPath);
}

auto MainWindow::onCustomRemove(const QModelIndex& index) -> void {
    if (!index.isValid()) return;
    const int i = index.row();
    if (i < 0 || i >= m_customApps.size()) return;

    const QString name = m_customApps[i].name;
    const auto btn = QMessageBox::question(
        this, "Remove Custom App",
        QString("Remove <b>%1</b> from your custom apps list?<br>"
                "(This does not delete the file.)").arg(name.toHtmlEscaped()),
        QMessageBox::Yes | QMessageBox::No
    );

    if (btn != QMessageBox::Yes) return;

    const auto entry = m_customApps.takeAt(i);

    if (!saveCustomApps()) {
        m_customApps.insert(i, entry);
        QMessageBox::warning(this, "Save Failed", "Could not save " + customAppsSettingsPath());
        return;
    }

    refreshCustomAppsTable();
    m_status->setText(QString("Removed custom app '%1'.").arg(name));
}

auto MainWindow::tickCountdowns() -> void {
    QStringList toStop;

    for (auto it = m_runningProcesses.begin(); it != m_runningProcesses.end(); ++it) {
        ProcessInfo& info = it.value();
        if (info.countdownSeconds < 0) continue;

        if (info.countdownSeconds == 0) {
            toStop.append(it.key());
        } else {
            --info.countdownSeconds;
            if (info.countdownSeconds == 0) {
                toStop.append(it.key());
            }
        }
    }

    for (const QString& key : toStop) {
        if (m_runningProcesses.contains(key)) {
            const QString name = m_runningProcesses[key].gameName;
            m_status->setText(QString("Timer expired – stopping %1").arg(name));
            stopProcess(key);
        }
    }
}

auto MainWindow::onSetTimer() -> void {
    QStringList selected;

    for (const auto& row : m_runningAppsTable->selectionModel()->selectedRows())
        selected.append(row.data(Qt::UserRole).toString());

    if (selected.isEmpty()) {
        QMessageBox::information(this, "No Selection",
            "Please select one or more running applications in the table first,\n"
            "then click 'Set Timer'.");
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("Set Countdown Timer");
    dialog.setMinimumWidth(320);

    m_dlgLayout = new QVBoxLayout(&dialog);
    m_dlgLayout->setSpacing(12);
    m_dlgLayout->setContentsMargins(16, 16, 16, 16);

    const int count = selected.size();

    const auto hint1 = QString("Set a countdown timer for <b>%1</b> selected application.<br>"
                      "It will be stopped automatically when the timer reaches 00:00:00.");

    const auto hint2 = QString("Set a countdown timer for <b>%1</b> selected applications.<br>"
                      "Each will be stopped automatically when the timer reaches 00:00:00.");

    m_infoLabel = new QLabel(count == 1 ? hint1.arg(count) : hint2.arg(count));
    m_infoLabel->setWordWrap(true);
    m_dlgLayout->addWidget(m_infoLabel);

    m_timeLabel = new QLabel("Duration (HH:MM:SS):");
    m_timeLabel->setObjectName("timeLabel");
    m_dlgLayout->addWidget(m_timeLabel);

    m_timeEdit = new QTimeEdit(QTime(0, 15, 0));
    m_timeEdit->setDisplayFormat("HH:mm:ss");
    m_timeEdit->setMinimumTime(QTime(0, 0, 1));
    m_timeEdit->setObjectName("timeEdit");
    m_dlgLayout->addWidget(m_timeEdit);

    m_btnRow = new QHBoxLayout();
    m_okBtn = new QPushButton("Set Timer");
    m_okBtn->setCursor(QCursor(Qt::PointingHandCursor));
    m_okBtn->setObjectName("okBtn");
    m_cancelBtn = new QPushButton("Cancel");
    m_cancelBtn->setCursor(QCursor(Qt::PointingHandCursor));
    m_cancelBtn->setObjectName("cancelBtn");

    connect(m_okBtn,     &QPushButton::clicked, &dialog, &QDialog::accept);
    connect(m_cancelBtn, &QPushButton::clicked, &dialog, &QDialog::reject);

    m_btnRow->addStretch();
    m_btnRow->addWidget(m_okBtn);
    m_btnRow->addWidget(m_cancelBtn);
    m_dlgLayout->addLayout(m_btnRow);

    if (dialog.exec() != QDialog::Accepted) return;

    const QTime t = m_timeEdit->time();
    const qint64 totalSeconds = t.hour() * 3600 + t.minute() * 60 + t.second();
    if (totalSeconds <= 0) return;

    for (const auto& key : selected) {
        if (m_runningProcesses.contains(key))
            m_runningProcesses[key].countdownSeconds = totalSeconds;
    }

    const QString timeStr = t.toString("HH:mm:ss");
    m_status->setText(
        count == 1 ?
        QString("Timer set: %1 for 1 application.").arg(timeStr)
        : QString("Timer set: %1 for %2 applications.").arg(timeStr).arg(count)
    );

    updateRunningAppsView();
}

auto static formatCountdown(const qint64 secs) -> QString {
    const int h = static_cast<int>(secs / 3600);
    const int m = static_cast<int>((secs % 3600) / 60);
    const int s = static_cast<int>(secs % 60);
    return QString("%1:%2:%3")
        .arg(h, 2, 10, QChar('0'))
        .arg(m, 2, 10, QChar('0'))
        .arg(s, 2, 10, QChar('0'));
}

auto MainWindow::updateRunningAppsView() -> void {
    QSet<QString> selectedKeys;

    for (const QModelIndexList selRows = m_runningAppsTable->selectionModel()->selectedRows(); const QModelIndex& idx : selRows) {
        const auto* item = m_runningAppsModel->item(idx.row(), 0);
        if (item) selectedKeys.insert(item->data(Qt::UserRole).toString());
    }

    m_runningAppsModel->removeRows(0, m_runningAppsModel->rowCount());

    int row = 0;
    for (auto it = m_runningProcesses.begin(); it != m_runningProcesses.end(); ++it) {
        const auto& info = it.value();

        m_nameItem = new QStandardItem(info.gameName);
        m_nameItem->setData(it.key(), Qt::UserRole);

        m_exeItem = new QStandardItem(info.exeName);

        QString pidStr = "N/A";
        if (info.process && info.process->state() == QProcess::Running) pidStr = QString::number(info.process->processId());
        m_pidItem = new QStandardItem(pidStr);

        if (info.countdownSeconds >= 0) {
            const QString countdownStr = formatCountdown(info.countdownSeconds);
            m_timeItem = new QStandardItem(countdownStr);

            if (info.countdownSeconds > 300)
                m_timeItem->setForeground(QColor(0x4CAF50));
            else if (info.countdownSeconds > 60)
                m_timeItem->setForeground(QColor(0xFF9800));
            else
                m_timeItem->setForeground(QColor(0xf44336));
            m_timeItem->setData(Qt::AlignCenter, Qt::TextAlignmentRole);
        } else {
            m_timeItem = new QStandardItem("—");
            m_timeItem->setData(Qt::AlignCenter, Qt::TextAlignmentRole);
        }

        m_actionItem = new QStandardItem("Stop");
        m_actionItem->setData("Stop", Qt::UserRole);
        m_actionItem->setData(it.key(), Qt::UserRole + 1);


        m_runningAppsModel->setItem(row, 0, m_nameItem);
        m_runningAppsModel->setItem(row, 1, m_exeItem);
        m_runningAppsModel->setItem(row, 2, m_pidItem);
        m_runningAppsModel->setItem(row, 3, m_timeItem);
        m_runningAppsModel->setItem(row, 4, m_actionItem);

        if (selectedKeys.contains(it.key())) {
            m_runningAppsTable->selectionModel()->select(
                m_runningAppsModel->index(row, 0),
                QItemSelectionModel::Select | QItemSelectionModel::Rows
            );
        }
        row++;
    }

    m_tabWidget->setTabText(1, QString("Running Apps (%1)").arg(m_runningProcesses.size()));
}

auto MainWindow::cachePath() -> QString {
#ifdef Q_OS_LINUX
    auto base = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
#else
    auto base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
#endif
    if (base.isEmpty()) base = QDir::homePath() + "/.dcquestcompleter_cache";
    return QDir(base).filePath("detectable.json");
}

auto MainWindow::rebuildGameList() -> void {
    m_model->loadFromJsonArray(m_games, m_includeWindows && m_includeWindows->isChecked());
    configureGamesTableColumns();
    m_status->setText(QString("Available games: %1").arg(m_model->rowCount()));
}

auto MainWindow::loadFromCacheIfAvailable() -> void {
    QFile f(cachePath());
    if (!f.open(QIODevice::ReadOnly)) return;
    const auto doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isArray()) return;
    m_games = doc.array();
    rebuildGameList();
    m_status->setText(QString("Loaded %1 games from cache.").arg(m_model->rowCount()));
}

auto MainWindow::fetchDetectable() -> void {
    if (m_reply) return;
    QNetworkRequest req(kDetectableUrl);
    req.setHeader(QNetworkRequest::UserAgentHeader, "DCQuestCompleter");
    req.setTransferTimeout(30000);
#ifdef Q_OS_LINUX
    // Qt's default CA store may not include a distribution or proxy bundle supplied via OpenSSL.
    const auto caFile = qEnvironmentVariable("SSL_CERT_FILE");
    if (!caFile.isEmpty() && QFileInfo(caFile).isFile()) {
        QFile bundle(caFile);
        if (bundle.open(QIODevice::ReadOnly)) {
            auto tls = req.sslConfiguration();
            tls.addCaCertificates(QSslCertificate::fromDevice(&bundle));
            req.setSslConfiguration(tls);
        }
    }
#endif
    m_reply = m_nam.get(req);
    connect(m_reply, &QNetworkReply::finished, this, &MainWindow::onDownloadFinished);
    m_status->setText("Fetching detectable apps from Discord…");
    m_refreshBtn->setEnabled(false);
}

auto MainWindow::onDownloadFinished() -> void {
    auto* reply = m_reply;
    m_reply = nullptr;
    m_refreshBtn->setEnabled(true);

    if (!reply) return;

    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        m_status->setText(QString("Network error: %1 — falling back to cache.").arg(reply->errorString()).arg(m_model->rowCount()));
        return;
    }

    const auto payload = reply->readAll();
    const auto doc = QJsonDocument::fromJson(payload);

    if (!doc.isArray() || doc.array().isEmpty()) {
        m_status->setText("Unexpected response. The previous game list was kept.");
        return;
    }

    m_games = doc.array();
    rebuildGameList();
    if (!saveJson(cachePath(), payload))
        m_status->setText("Game list loaded, but the cache could not be saved.");
}

auto MainWindow::onStartFromRow(const QModelIndex& idxProxy) -> void {
    const auto idx = m_proxy->mapToSource(idxProxy);

    if (!idx.isValid()) return;

    const auto id = idx.siblingAtColumn(GameModel::Id).data().toString();
    const auto name = idx.siblingAtColumn(GameModel::Name).data().toString();
    const auto executables = m_model->executables(idx.row());

    if (executables.isEmpty()) {
        QMessageBox::warning(this, "No Executables",
            QString("No executables found for %1 on this platform.").arg(name));
        return;
    }

    QString selectedExe;
    if (executables.size() > 1) {
        QDialog dialog(this);
        dialog.setWindowTitle("Select Executable");
        m_layout = new QVBoxLayout(&dialog);

        m_label = new QLabel(QString(
            "Multiple executables found for <b>%1</b>.<br>Please select which one to launch:").arg(name.toHtmlEscaped()));
        m_label->setWordWrap(true);
        m_layout->addWidget(m_label);

        m_combo = new QComboBox();
        m_combo->setObjectName("combo");
        m_combo->addItems(executables);
        m_layout->addWidget(m_combo);

        m_buttonBox = new QHBoxLayout();
        m_okBtn = new QPushButton("Launch");
        m_okBtn->setCursor(Qt::PointingHandCursor);
        m_okBtn->setObjectName("okBtn");

        m_cancelBtn = new QPushButton("Cancel");
        m_cancelBtn->setCursor(Qt::PointingHandCursor);
        m_cancelBtn->setObjectName("cancelBtn");

        connect(m_okBtn, &QPushButton::clicked, &dialog, &QDialog::accept);
        connect(m_cancelBtn, &QPushButton::clicked, &dialog, &QDialog::reject);

        m_buttonBox->addStretch();
        m_buttonBox->addWidget(m_okBtn);
        m_buttonBox->addWidget(m_cancelBtn);
        m_layout->addLayout(m_buttonBox);

        if (dialog.exec() == QDialog::Accepted)
            selectedExe = m_combo->currentText();
        else
            return;
    } else {
        selectedExe = executables.first();
    }

    launch(id + "::" + selectedExe, name, selectedExe);
}

auto MainWindow::launch(const QString& key, const QString& name, const QString& filename,const QString& customFolder) -> void {
    if (m_runningProcesses.contains(key)) {
        m_status->setText(QString("%1 (%2) is already running.").arg(name, filename));
        return;
    }

    auto* proc = new RunnerProcess(this);

    if (QString error; !proc->prepare(filename, customFolder, error)) {
        delete proc;
        m_status->setText("Launch failed. " + error);
        QMessageBox::critical(this, "Launch Error", error);

        return;
    }

    m_runningProcesses.insert(key, ProcessInfo{proc, name, filename});
    const bool fromCustomApps = !customFolder.isEmpty();
    connect(proc, &QProcess::started, this, [this, name, filename, fromCustomApps]() {
        m_status->setText(QString("Started %1 (%2)").arg(name, filename));
        updateRunningAppsView();

        if (fromCustomApps && m_tabWidget->currentWidget() == m_customTab)
            m_tabWidget->setCurrentWidget(m_runningTab);
    });
    connect(proc, &QProcess::finished, this, [this, key, name](int, QProcess::ExitStatus) {
        finishProcess(key, QString("%1 stopped.").arg(name));
    });
    connect(proc, &QProcess::errorOccurred, this, [this, proc, key, name](QProcess::ProcessError e) {
        // Crashed also emits finished, including when a process is killed on Linux.
        if (e == QProcess::FailedToStart) {
            QString reason = proc->errorString();
#ifdef Q_OS_LINUX
            reason += " Check execute permissions and whether the filesystem is mounted noexec.";
#endif
            finishProcess(key, QString("Cannot start %1: %2").arg(name, reason));
        }
    });
    proc->start();
}

auto MainWindow::finishProcess(const QString& key, const QString& message) -> void {
    const auto info = m_runningProcesses.take(key);

    if (!info.process) return;

    info.process->releaseFiles();
    info.process->deleteLater();

    m_status->setText(message);

    updateRunningAppsView();
}

auto MainWindow::onStopFromRunningTab(const QModelIndex& index) -> void {
    if (!index.isValid() || index.row() >= m_runningAppsModel->rowCount()) return;

    const auto* item = m_runningAppsModel->item(index.row(), 0);

    if (!item) return;

    stopProcess(item->data(Qt::UserRole).toString());
}

auto MainWindow::stopProcess(const QString& instanceKey) -> void {
    // finished removes the entry, so never hold a reference into the hash across a wait.
    auto* proc = m_runningProcesses.value(instanceKey).process;

    if (!proc) return;

    if (proc->state() == QProcess::Starting)
        proc->waitForStarted(2000);

    if (proc->state() == QProcess::NotRunning)
        return;

#ifdef Q_OS_LINUX
    proc->closeWriteChannel();
#else
    proc->terminate();
#endif
    if (!proc->waitForFinished(2000) && proc->state() != QProcess::NotRunning) {
        proc->kill();
        proc->waitForFinished(2000);
    }
}

auto MainWindow::onStopAll() -> void {
    if (m_runningProcesses.isEmpty()) {
        QMessageBox::information(this, "No Running Apps",
            "There are no applications currently running.");
        return;
    }

    const auto reply = QMessageBox::question(this, "Stop All",
        QString("Are you sure you want to stop all %1 running application(s)?")
            .arg(m_runningProcesses.size()),
        QMessageBox::Yes | QMessageBox::No);

    if (reply == QMessageBox::Yes) {
        for (QStringList keys = m_runningProcesses.keys(); const QString& key : keys) stopProcess(key);
        m_status->setText("All applications stopped.");
    }
}

auto MainWindow::configureGamesTableColumns() const -> void {
    if (!m_model || !m_table) return;

    auto* header = m_table->horizontalHeader();
    header->setStretchLastSection(false);
    header->setSectionResizeMode(GameModel::Name, QHeaderView::Stretch);
    header->setSectionResizeMode(GameModel::Id, QHeaderView::ResizeToContents);
    header->setSectionResizeMode(GameModel::Source, QHeaderView::ResizeToContents);
    header->setSectionResizeMode(GameModel::StartButton, QHeaderView::ResizeToContents);
#ifdef Q_OS_WIN
    m_table->hideColumn(GameModel::Source);
#endif
}

auto MainWindow::isSystemDarkMode() -> bool {
#ifdef Q_OS_WIN
    const QSettings reg(
        R"(HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize)", QSettings::NativeFormat);

    return reg.value("AppsUseLightTheme", 1).toInt() == 0;
#else
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    const auto scheme = QGuiApplication::styleHints()->colorScheme();

    if (scheme != Qt::ColorScheme::Unknown)
        return scheme == Qt::ColorScheme::Dark;
#endif
    return QApplication::palette().color(QPalette::Window).lightness() < 128;
#endif
}

auto MainWindow::applyTheme() -> void {
    QString dynamicStyle;

    if (QFile baseStyle(":/style/style.qss"); baseStyle.open(QFile::ReadOnly)) {
        dynamicStyle += baseStyle.readAll();
        baseStyle.close();
    }

    if (QFile themeStyle(m_darkMode ? ":/style/style_dark.qss" : ":/style/style_light.qss"); themeStyle.open(QFile::ReadOnly)) {
        dynamicStyle += themeStyle.readAll();
        themeStyle.close();
    }

    setStyleSheet(dynamicStyle);

    m_refreshBtn->setCursor(Qt::PointingHandCursor);
    m_customBrowseBtn->setCursor(Qt::PointingHandCursor);
    m_customAddBtn->setCursor(Qt::PointingHandCursor);
}
