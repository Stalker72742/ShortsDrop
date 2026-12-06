#include "AppController.h"
#include "Logging.h"
#include "TrayIcon.h"

#include <QApplication>
#include <QDir>
#include <QFont>
#include <QLockFile>
#include <QMessageBox>
#include <QQmlApplicationEngine>
#include <QQuickWindow>

int main(int argc, char* argv[])
{
    // QApplication: the tray icon, its menu and the file dialog are widgets
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("ShortsDrop"));
    QApplication::setApplicationVersion(QStringLiteral(SD_VERSION));
    QApplication::setFont(QFont(QStringLiteral("Segoe UI"), 10));
    QApplication::setWindowIcon(TrayIcon::appIcon());
    // The overlay hides instead of closing; only "Quit" in the tray ends the process
    QApplication::setQuitOnLastWindowClosed(false);

    Logging::install(QStringLiteral("shortsdrop"));
    qInfo() << "ShortsDrop" << SD_VERSION << "started from" << QCoreApplication::applicationDirPath();

    // Two instances would both hook the keyboard and download every link twice
    QLockFile lock(QDir::tempPath() + QStringLiteral("/ShortsDrop.lock"));
    lock.setStaleLockTime(0);
    if (!lock.tryLock(100)) {
        QMessageBox::information(nullptr, QStringLiteral("ShortsDrop"),
                                 QObject::tr("ShortsDrop уже запущен, ищи его в трее."));
        return 0;
    }

    AppController controller(nullptr);

    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     []() { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
    engine.loadFromModule("ShortsDrop", "Overlay");

    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
    if (!window)
        return -1;
    // Showing the overlay must not take focus away from the browser/game.
    // Read by Qt's Windows platform plugin (the QWindow side of WA_ShowWithoutActivating).
    window->setProperty("_q_showWithoutActivating", true);

    TrayIcon tray(&controller);
    controller.start();

    return QApplication::exec();
}
