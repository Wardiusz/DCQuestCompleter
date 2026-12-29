#include "headers/MainWindow.h"
#include <QApplication>
#include <QIcon>
#ifdef Q_OS_LINUX
#include "DesktopEntry.h"
#endif

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("DCQuestCompleter");
    app.setWindowIcon(QIcon(":/icon.png"));
#ifdef Q_OS_LINUX
    const auto desktopId = installedDesktopId();
    if (!desktopId.isEmpty())
        app.setDesktopFileName(desktopId);
#endif

    MainWindow window(nullptr, !app.arguments().contains("--offline"));
    window.show();
    return app.exec();
}
