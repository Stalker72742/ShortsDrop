#include "Telegram.h"

#include <windows.h>
#include <tlhelp32.h>

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

namespace
{
    QString runningTelegramPath()
    {
        QString result;
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snapshot == INVALID_HANDLE_VALUE)
            return result;

        PROCESSENTRY32W entry{};
        entry.dwSize = sizeof(entry);
        for (BOOL ok = Process32FirstW(snapshot, &entry); ok && result.isEmpty(); ok = Process32NextW(snapshot, &entry)) {
            if (_wcsicmp(entry.szExeFile, L"Telegram.exe") != 0)
                continue;
            HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID);
            if (!process)
                continue;
            wchar_t buffer[MAX_PATH * 2];
            DWORD size = DWORD(std::size(buffer));
            if (QueryFullProcessImageNameW(process, 0, buffer, &size))
                result = QDir::fromNativeSeparators(QString::fromWCharArray(buffer, int(size)));
            CloseHandle(process);
        }
        CloseHandle(snapshot);
        return result;
    }
}

QString Telegram::detectPath()
{
    const QString running = runningTelegramPath();
    // The Microsoft Store build lives in WindowsApps and can't be started by path
    if (!running.isEmpty() && !running.contains(QLatin1String("WindowsApps"), Qt::CaseInsensitive))
        return running;

    const QStringList candidates = {
        qEnvironmentVariable("APPDATA") + QStringLiteral("/Telegram Desktop/Telegram.exe"),
        qEnvironmentVariable("ProgramFiles") + QStringLiteral("/Telegram Desktop/Telegram.exe"),
        qEnvironmentVariable("LOCALAPPDATA") + QStringLiteral("/Programs/Telegram Desktop/Telegram.exe"),
    };
    for (const auto& path : candidates) {
        if (QFileInfo::exists(path))
            return QDir::fromNativeSeparators(path);
    }
    return {};
}

bool Telegram::sendFile(const QString& telegramExe, const QString& file, QString* error)
{
    if (telegramExe.isEmpty() || !QFileInfo::exists(telegramExe)) {
        if (error)
            *error = QObject::tr("Не найден Telegram.exe, укажи путь в настройках");
        return false;
    }
    const bool ok = QProcess::startDetached(telegramExe,
                                            { QStringLiteral("-sendpath"), QDir::toNativeSeparators(file) },
                                            QFileInfo(telegramExe).absolutePath());
    if (!ok && error)
        *error = QObject::tr("Не удалось запустить Telegram");
    qInfo() << "Telegram -sendpath" << file << (ok ? "started" : "FAILED");
    return ok;
}
