#include "Logging.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QTextStream>

#include <cstdio>

namespace
{
    QFile   logFile;
    QMutex  logMutex;

    void handler(QtMsgType type, const QMessageLogContext&, const QString& msg)
    {
        const char* level = "D";
        switch (type) {
            case QtDebugMsg:    level = "D"; break;
            case QtInfoMsg:     level = "I"; break;
            case QtWarningMsg:  level = "W"; break;
            case QtCriticalMsg: level = "E"; break;
            case QtFatalMsg:    level = "F"; break;
        }
        const QString line = QStringLiteral("%1 [%2] %3\n")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz")), QLatin1String(level), msg);

        QMutexLocker lock(&logMutex);
        if (logFile.isOpen()) {
            logFile.write(line.toUtf8());
            logFile.flush();
        }
        std::fputs(line.toLocal8Bit().constData(), stderr);
    }
}

void Logging::install(const QString& baseName)
{
    const QString dir = QCoreApplication::applicationDirPath() + QStringLiteral("/logs");
    QDir().mkpath(dir);
    logFile.setFileName(dir + QLatin1Char('/') + baseName + QStringLiteral(".log"));
    logFile.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text);
    qInstallMessageHandler(handler);
}
