#include "RunnerProcess.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#ifdef Q_OS_LINUX
#include <sys/stat.h>
#endif

QString RunnerProcess::runnerPath() {
#ifdef Q_OS_WIN
    const auto name = QStringLiteral("runner.exe");
#else
    const auto name = QStringLiteral("dcquest-runner");
#endif
    return QDir(QCoreApplication::applicationDirPath()).filePath(name);
}

QString RunnerProcess::executableName(QString name, bool custom) {
    name = name.trimmed().replace('\\', '/');
    if (name.isEmpty() || name.contains(QChar::Null) || name.contains(':') ||
        QDir::isAbsolutePath(name) || (custom && name.contains('/')))
        return {};

    for (const auto& part : name.split('/')) {
        if (part.isEmpty() || part == "." || part == "..")
            return {};
#ifdef Q_OS_WIN
        if (part.endsWith(' ') || part.endsWith('.'))
            return {};
#endif
    }

#ifdef Q_OS_WIN
    if (!name.endsWith(".exe", Qt::CaseInsensitive))
        name += ".exe";
#endif
    return name;
}

bool RunnerProcess::prepare(const QString& name, const QString& customFolder, QString& error) {
    const bool custom = !customFolder.isEmpty();
    const QString relative = executableName(name, custom);
    if (relative.isEmpty()) {
        error = "Invalid executable name.";
        return false;
    }
    const auto source = runnerPath();
    if (!QFileInfo(source).isFile()) {
        error = "Missing runner: " + source;
        return false;
    }

    QString folder = customFolder;
    if (custom) {
        if (!QDir::isAbsolutePath(folder) || !QFileInfo(folder).isDir()) {
            error = "Choose an existing folder with an absolute path.";
            return false;
        }
    } else {
#ifdef Q_OS_LINUX
        // Many Linux systems mount /tmp with noexec.
        const auto base = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
#else
        const auto base = QDir::tempPath();
#endif
        if (base.isEmpty() || !QDir().mkpath(base)) {
            error = "Could not create the application cache directory.";
            return false;
        }
        m_tempDir = std::make_unique<QTemporaryDir>(QDir(base).filePath("DCQuestCompleter-XXXXXX"));
        if (!m_tempDir->isValid()) {
            error = m_tempDir->errorString();
            return false;
        }
        folder = m_tempDir->path();
        if (!QDir(folder).mkpath(QFileInfo(relative).path())) {
            error = "Could not create the executable directory.";
            return false;
        }
    }

    const QString destination = QDir(folder).filePath(relative);
    const QFileInfo target(destination);
    if (target.exists() || target.isSymLink()) {
        error = "File already exists. Choose another filename or folder.\n" + destination;
        return false;
    }

    QFile runner(source);
    if (!runner.copy(destination)) {
        error = QString("Cannot copy the runner to %1. %2").arg(destination, runner.errorString());
        return false;
    }
#ifdef Q_OS_LINUX
    if (!QFile::setPermissions(destination, QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                                              QFileDevice::ExeOwner)) {
        QFile::remove(destination);
        error = "Cannot set executable permissions on " + destination;
        return false;
    }
    if (custom) {
        // Keep the inode alive so a replacement at this path cannot be mistaken for our copy.
        m_customHandle.setFileName(destination);
        if (!m_customHandle.open(QIODevice::ReadOnly)) {
            error = "Cannot track the temporary file at " + destination;
            return false;
        }
    }
#endif
    if (custom)
        m_customCopy = destination;
    setProgram(destination);
    setWorkingDirectory(folder);
    return true;
}

void RunnerProcess::releaseFiles() {
    m_tempDir.reset();
    if (m_customCopy.isEmpty())
        return;

#ifdef Q_OS_LINUX
    struct stat original{}, current{};
    const bool sameFile = fstat(m_customHandle.handle(), &original) == 0 &&
        lstat(QFile::encodeName(m_customCopy).constData(), &current) == 0 &&
        original.st_dev == current.st_dev && original.st_ino == current.st_ino;
    m_customHandle.close();
    if (sameFile)
        QFile::remove(m_customCopy);
#else
    QFile::remove(m_customCopy);
#endif
    m_customCopy.clear();
}

RunnerProcess::~RunnerProcess() {
    if (state() != NotRunning) {
        kill();
        waitForFinished(3000);
    }
    releaseFiles();
}
