#include "VideoPool.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>

namespace
{
    bool isVideoSuffix(const QString& suffix)
    {
        static const QStringList known = { "mp4", "webm", "mkv", "mov", "m4v" };
        return known.contains(suffix.toLower());
    }
}

QList<VideoPool::Entry> VideoPool::entries(const QString& dir)
{
    QList<Entry> result;
    const auto files = QDir(dir).entryInfoList(QDir::Files);
    for (const auto& info : files) {
        if (!isVideoSuffix(info.suffix()))
            continue;
        bool ok = false;
        const int index = info.completeBaseName().toInt(&ok);
        if (ok && index > 0)
            result.append({ index, info.absoluteFilePath() });
    }
    std::sort(result.begin(), result.end(), [](const Entry& a, const Entry& b) { return a.index < b.index; });
    return result;
}

int VideoPool::nextIndex(const QString& dir)
{
    // Leftover temp files count too, so a new download never collides with them
    int maxIndex = 0;
    const auto names = QDir(dir).entryList(QDir::Files);
    for (const auto& name : names) {
        bool ok = false;
        const int index = name.section(QLatin1Char('.'), 0, 0).toInt(&ok);
        if (ok)
            maxIndex = std::max(maxIndex, index);
    }
    return maxIndex + 1;
}

void VideoPool::prune(const QString& dir, int limit)
{
    auto list = entries(dir);
    limit = std::max(1, limit);
    while (list.size() > limit) {
        const auto entry = list.takeFirst();
        if (QFile::remove(entry.path))
            qInfo() << "Pool: removed" << entry.path;
        else
            qWarning() << "Pool: cannot remove" << entry.path;
    }
}

void VideoPool::removeIndex(const QString& dir, int index)
{
    const QString prefix = QString::number(index) + QLatin1Char('.');
    const auto names = QDir(dir).entryList(QDir::Files);
    for (const auto& name : names) {
        if (name.startsWith(prefix))
            QFile::remove(dir + QLatin1Char('/') + name);
    }
}
