#pragma once

#include <QString>
#include <QList>

// Downloaded videos live in one folder as 1.mp4, 2.mp4, ... The next file gets
// the highest index + 1; once there are more than `limit` files the lowest
// indexes (the oldest) are deleted.
namespace VideoPool
{
    struct Entry
    {
        int     index = 0;
        QString path;
    };

    // Final video files only, sorted by index. Temp files like "5.f399.mp4"
    // or "5.mp4.part" are not entries.
    QList<Entry> entries(const QString& dir);

    int nextIndex(const QString& dir);

    // Deletes the oldest entries until at most `limit` remain; returns how many
    void prune(const QString& dir, int limit);

    // Deletes everything belonging to one index (leftovers of a failed download)
    void removeIndex(const QString& dir, int index);
}
