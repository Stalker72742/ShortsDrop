#pragma once

#include <QObject>

class QSystemTrayIcon;
class QMenu;
class AppController;

// Tray icon: the overlay is a frameless tool window without a taskbar button,
// so this is the always-reachable way to show it or quit.
class TrayIcon : public QObject
{
    Q_OBJECT
public:
    explicit TrayIcon(AppController* app, QObject* parent = nullptr);
    ~TrayIcon() override;

    static QIcon appIcon();

private:
    QSystemTrayIcon* tray = nullptr;
    QMenu* menu = nullptr;
};
