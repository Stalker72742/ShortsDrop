#pragma once

#include <QString>

namespace Telegram
{
    // Telegram.exe of Telegram Desktop: a running instance first, then the usual install folders.
    // Empty when not found.
    QString detectPath();

    // `Telegram.exe -sendpath <file>`: opens Telegram's "choose a chat" dialog with the file
    // attached. With Telegram already running the request goes to that instance.
    bool sendFile(const QString& telegramExe, const QString& file, QString* error);
}
