#pragma once

#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <memory>

class RunnerProcess final : public QProcess {
public:
    using QProcess::QProcess;
    ~RunnerProcess() override;

    static QString executableName(QString name, bool custom);
    static QString runnerPath();

    // A nonempty folder selects a user directory, which must never be removed.
    bool prepare(const QString& name, const QString& customFolder, QString& error);
    void releaseFiles();

private:
    std::unique_ptr<QTemporaryDir> m_tempDir;
    QString m_customCopy;
#ifdef Q_OS_LINUX
    QFile m_customHandle;
#endif
};
