#include "mainwindow.h"
#include "uqtheme.h"

#include <QApplication>
#include <QIcon>

#include <cstdio>
#include <string_view>

int main(int argc, char *argv[]) {
    // Asked in a terminal: answer and leave, before Qt needs a display.
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--version" || arg == "-v" || arg == "-V") {
            std::puts("xzram-qt " XZRAM_QT_VERSION);
            return 0;
        }
        if (arg == "--help" || arg == "-h") {
            std::puts("Usage: xzram-qt\n\nOpens the XZram window (memory and swap). "
                      "The command line is `xzram`.");
            return 0;
        }
    }
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("xzram-qt"));
    QApplication::setApplicationDisplayName(QStringLiteral("XZram"));
    QApplication::setOrganizationName(QStringLiteral("XZram"));
    QApplication::setApplicationVersion(QStringLiteral(XZRAM_QT_VERSION));
    QApplication::setDesktopFileName(QStringLiteral("io.github.XZram"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/xzram-icon.png")));

    UqTheme::install(&app);

    MainWindow window;
    window.show();
    return app.exec();
}
