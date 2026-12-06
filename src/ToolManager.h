#pragma once

#include <QDateTime>
#include <QObject>
#include <QPointer>
#include <QStringList>

class QNetworkAccessManager;
class QNetworkReply;
class QFile;

// Finds the external tools the download needs.
//
// yt-dlp: one on PATH is used as is and never touched. Otherwise the app keeps
// its own copy in <toolsDir>/yt-dlp.exe: it asks GitHub for the latest release
// tag and, when it differs from the one stored next to the exe, downloads the
// new yt-dlp.exe and replaces the old file (no "yt-dlp -U" self-update).
//
// ffmpeg (merges the separate video and audio streams) and a JS runtime
// (yt-dlp needs one to solve YouTube's signature challenges) are only looked up.
class ToolManager : public QObject
{
    Q_OBJECT
public:
    ToolManager(const QString& toolsDir, QNetworkAccessManager* network, QObject* parent = nullptr);

    // Async. Emits ready() or failed(). forceCheck asks GitHub even if checked recently.
    void ensureYtDlp(bool forceCheck = false);
    [[nodiscard]] bool isBusy() const { return busy; }

    [[nodiscard]] QString ytDlpPath() const { return ytDlp; }
    [[nodiscard]] bool ytDlpFromPath() const { return fromPath; }
    [[nodiscard]] QString ytDlpVersion() const { return version; }

    // Extra yt-dlp arguments for ffmpeg and the JS runtime
    [[nodiscard]] QStringList toolArgs() const;
    [[nodiscard]] bool hasFfmpeg() const;
    [[nodiscard]] QString jsRuntimeName() const;

    [[nodiscard]] QString summary() const;

signals:
    void progress(const QString& text, double fraction); // fraction < 0: unknown
    void ready();
    void failed(const QString& error);
    void summaryChanged();

private:
    void checkLatest();
    void download(const QString& tag);
    void finishOk();
    void finishFail(const QString& error);
    void readState();
    void writeState();
    void queryPathVersion();

    [[nodiscard]] QString localExe() const;
    [[nodiscard]] QString stateFile() const;
    [[nodiscard]] QString ffmpegDir() const;

    QString toolsDir;
    QNetworkAccessManager* network = nullptr;

    QString ytDlp;
    bool fromPath = false;
    QString version;       // installed tag, or `yt-dlp --version` for the PATH one
    QDateTime lastCheck;   // last successful GitHub check
    bool busy = false;

    QPointer<QNetworkReply> reply;
    QFile* downloadFile = nullptr;
};
