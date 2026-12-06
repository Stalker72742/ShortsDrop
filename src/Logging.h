#pragma once

class QString;

namespace Logging
{
    // Every qDebug/qWarning/... (Qt's own included) goes to <exe dir>/logs/<baseName>.log,
    // truncated on start. The app is a GUI-subsystem exe, so there is no console otherwise.
    void install(const QString& baseName);
}
