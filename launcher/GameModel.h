#pragma once
#include "RunnerProcess.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QStandardItemModel>

class GameModel final : public QStandardItemModel {
    Q_OBJECT
public:
    enum Columns {
        Name,
        Id,
        Source,
        StartButton,
        ColCount
    };

    explicit GameModel(QObject* parent = nullptr) : QStandardItemModel(parent) {
        setHorizontalHeaderLabels({"Name", "ID", "Name source", "Action"});
    }

    auto loadFromJsonArray(const QJsonArray& games, bool includeWindows = false) -> void {
        removeRows(0, rowCount());

        for (const auto& value : games) {
            const auto obj = value.toObject();
            const auto name = obj.value("name").toString();
            const auto id = obj.value("id").toVariant().toString();

            if (name.isEmpty() || id.isEmpty())
                continue;

            QStringList linuxNames, windowsNames;

            const auto entries = obj.value("executables").toArray();
            for (const auto& entry : entries) {
                const auto executable = entry.toObject();
                const auto os = executable.value("os").toString();
                const auto filename = RunnerProcess::executableName(executable.value("name").toString(), false);
                if (filename.isEmpty())
                    continue;

                if (os == "linux")
                    linuxNames.append(filename);
                else if (os == "win32")
                    windowsNames.append(filename);
            }

#ifdef Q_OS_LINUX
            const bool useLinux = !linuxNames.isEmpty();
            if (!useLinux && !includeWindows)
                continue;
#else
            Q_UNUSED(includeWindows);
            const bool useLinux = false;
#endif
            auto& names = useLinux ? linuxNames : windowsNames;
            if (names.isEmpty())
                continue;
            names.removeDuplicates();

            auto* title = new QStandardItem(name);
            title->setData(names, Qt::UserRole);
            appendRow({title, new QStandardItem(id), new QStandardItem(useLinux ? "Linux" : "Windows"),
                       new QStandardItem("Start")});
        }
    }

    QStringList executables(int row) const {
        return index(row, Name).data(Qt::UserRole).toStringList();
    }
};
