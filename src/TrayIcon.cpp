#include "TrayIcon.h"

#include "AppController.h"

#include <QApplication>
#include <QIcon>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QSystemTrayIcon>

QIcon TrayIcon::appIcon()
{
    QIcon icon;
    for (int size : { 16, 20, 24, 32, 48, 64, 256 }) {
        QPixmap pixmap(size, size);
        pixmap.fill(Qt::transparent);
        QPainter p(&pixmap);
        p.setRenderHint(QPainter::Antialiasing);

        // Rounded red tile with a white play triangle and a "drop" arrow
        const qreal s = size;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#e5534b"));
        p.drawRoundedRect(QRectF(s * 0.06, s * 0.06, s * 0.88, s * 0.88), s * 0.22, s * 0.22);

        QPainterPath tri;
        tri.moveTo(s * 0.38, s * 0.26);
        tri.lineTo(s * 0.74, s * 0.46);
        tri.lineTo(s * 0.38, s * 0.66);
        tri.closeSubpath();
        p.setBrush(Qt::white);
        p.drawPath(tri);
        p.drawRoundedRect(QRectF(s * 0.26, s * 0.74, s * 0.48, s * 0.08), s * 0.04, s * 0.04);
        p.end();
        icon.addPixmap(pixmap);
    }
    return icon;
}

TrayIcon::TrayIcon(AppController* app, QObject* parent)
    : QObject(parent)
{
    menu = new QMenu();
    menu->setStyleSheet(QStringLiteral(
        "QMenu { background: #222327; color: #e6e6e8; border: 1px solid #34353b; padding: 4px; }"
        "QMenu::item { padding: 6px 18px; border-radius: 4px; }"
        "QMenu::item:selected { background: #323339; }"
        "QMenu::separator { height: 1px; background: #34353b; margin: 4px 6px; }"));

    menu->addAction(tr("Показать / скрыть окно"), app, &AppController::toggleOverlay);
    menu->addAction(tr("Скачать из буфера"), app, &AppController::downloadFromClipboard);
    menu->addAction(tr("Открыть папку с видео"), app, &AppController::openVideosFolder);
    menu->addSeparator();
    menu->addAction(tr("Выход"), qApp, &QApplication::quit);

    tray = new QSystemTrayIcon(appIcon(), this);
    tray->setToolTip(QStringLiteral("ShortsDrop"));
    tray->setContextMenu(menu);
    connect(tray, &QSystemTrayIcon::activated, app, [app](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger)
            app->toggleOverlay();
    });
    tray->show();
}

TrayIcon::~TrayIcon()
{
    delete menu;
}
