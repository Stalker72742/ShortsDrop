#include "ToolManager.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QStandardPaths>

namespace
{
    constexpr auto LatestApi = "https://api.github.com/repos/yt-dlp/yt-dlp/releases/latest";
    constexpr auto AssetUrl = "https://github.com/yt-dlp/yt-dlp/releases/download/%1/yt-dlp.exe";
    constexpr qint64 CheckIntervalSecs = 6 * 60 * 60;

    QNetworkRequest makeRequest(const QUrl& url)
    {
        QNetworkRequest request(url);
        request.setHeader(QNetworkRequest::UserAgentHeader, QByteArrayLiteral("ShortsDrop/" SD_VERSION));
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        request.setTransferTimeout(30000);
        return request;
    }
}

ToolManager::ToolManager(const QString& dir, QNetworkAccessManager* net, QObject* parent)
    : QObject(parent)
    , toolsDir(dir)
    , network(net)
{
    QDir().mkpath(toolsDir);
    readState();
}

QString ToolManager::localExe() const { return toolsDir + QStringLiteral("/yt-dlp.exe"); }
QString ToolManager::stateFile() const { return toolsDir + QStringLiteral("/yt-dlp.json"); }

void ToolManager::readState()
{
    QFile file(stateFile());
    if (!file.open(QIODevice::ReadOnly))
        return;
    const auto obj = QJsonDocument::fromJson(file.readAll()).object();
    if (QFileInfo::exists(localExe()))
        version = obj.value(QStringLiteral("tag")).toString();
    lastCheck = QDateTime::fromString(obj.value(QStringLiteral("checked")).toString(), Qt::ISODate);
}

void ToolManager::writeState()
{
    QFile file(stateFile());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    QJsonObject obj;
    obj.insert(QStringLiteral("tag"), version);
    obj.insert(QStringLiteral("checked"), lastCheck.toString(Qt::ISODate));
    file.write(QJsonDocument(obj).toJson());
}

void ToolManager::ensureYtDlp(bool forceCheck)
{
    if (busy)
        return; // the running check ends with ready()/failed() for everyone

    const QString onPath = QStandardPaths::findExecutable(QStringLiteral("yt-dlp"));
    if (!onPath.isEmpty()) {
        const bool first = ytDlp != onPath;
        ytDlp = onPath;
        fromPath = true;
        if (first) {
            qInfo() << "Using yt-dlp from PATH:" << onPath;
            queryPathVersion();
        }
        emit ready();
        return;
    }

    fromPath = false;
    const bool haveLocal = QFileInfo::exists(localExe());
    if (haveLocal) {
        ytDlp = localExe();
        const bool recent = lastCheck.isValid() && lastCheck.secsTo(QDateTime::currentDateTimeUtc()) < CheckIntervalSecs;
        if (recent && !forceCheck) {
            emit ready();
            return;
        }
    }

    busy = true;
    checkLatest();
}

void ToolManager::queryPathVersion()
{
    auto* proc = new QProcess(this);
    connect(proc, &QProcess::finished, this, [this, proc]() {
        version = QString::fromUtf8(proc->readAllStandardOutput()).trimmed();
        proc->deleteLater();
        emit summaryChanged();
    });
    proc->start(ytDlp, { QStringLiteral("--version") });
}

void ToolManager::checkLatest()
{
    emit progress(tr("Проверяю версию yt-dlp…"), -1);
    reply = network->get(makeRequest(QUrl(QString::fromLatin1(LatestApi))));
    connect(reply, &QNetworkReply::finished, this, [this, r = reply.data()]() {
        r->deleteLater();
        const bool haveLocal = QFileInfo::exists(localExe());

        if (r->error() != QNetworkReply::NoError) {
            qWarning() << "yt-dlp release check failed:" << r->errorString();
            if (haveLocal)
                finishOk(); // offline: the copy we have is better than nothing
            else
                finishFail(tr("Не удалось узнать версию yt-dlp: %1").arg(r->errorString()));
            return;
        }

        const QString tag = QJsonDocument::fromJson(r->readAll()).object().value(QStringLiteral("tag_name")).toString();
        if (tag.isEmpty()) {
            if (haveLocal)
                finishOk();
            else
                finishFail(tr("GitHub не вернул версию yt-dlp"));
            return;
        }

        if (haveLocal && tag == version) {
            lastCheck = QDateTime::currentDateTimeUtc();
            writeState();
            finishOk();
            return;
        }
        qInfo() << "yt-dlp: installed" << (version.isEmpty() ? QStringLiteral("none") : version) << "latest" << tag;
        download(tag);
    });
}

void ToolManager::download(const QString& tag)
{
    emit progress(tr("Скачиваю yt-dlp %1…").arg(tag), 0);

    const QString tmpPath = localExe() + QStringLiteral(".download");
    QFile::remove(tmpPath);
    downloadFile = new QFile(tmpPath, this);
    if (!downloadFile->open(QIODevice::WriteOnly)) {
        delete downloadFile;
        downloadFile = nullptr;
        finishFail(tr("Не могу записать %1").arg(QDir::toNativeSeparators(tmpPath)));
        return;
    }

    auto request = makeRequest(QUrl(QString::fromLatin1(AssetUrl).arg(tag)));
    request.setTransferTimeout(60000);
    reply = network->get(request);

    connect(reply, &QNetworkReply::readyRead, this, [this, r = reply.data()]() {
        if (downloadFile)
            downloadFile->write(r->readAll());
    });
    connect(reply, &QNetworkReply::downloadProgress, this, [this, tag](qint64 received, qint64 total) {
        emit progress(tr("Скачиваю yt-dlp %1…").arg(tag), total > 0 ? double(received) / double(total) : -1);
    });
    connect(reply, &QNetworkReply::finished, this, [this, tag, tmpPath, r = reply.data()]() {
        r->deleteLater();
        downloadFile->write(r->readAll());
        downloadFile->close();
        const qint64 size = downloadFile->size();
        delete downloadFile;
        downloadFile = nullptr;

        const bool haveLocal = QFileInfo::exists(localExe());
        if (r->error() != QNetworkReply::NoError || size < 1024 * 1024) {
            QFile::remove(tmpPath);
            qWarning() << "yt-dlp download failed:" << r->errorString() << "size" << size;
            if (haveLocal)
                finishOk();
            else
                finishFail(tr("Не удалось скачать yt-dlp: %1").arg(r->errorString()));
            return;
        }

        // Replace the old exe with the new one
        if (haveLocal && !QFile::remove(localExe())) {
            QFile::remove(tmpPath);
            finishFail(tr("Старый yt-dlp.exe занят, не могу заменить"));
            return;
        }
        if (!QFile::rename(tmpPath, localExe())) {
            finishFail(tr("Не могу переименовать скачанный yt-dlp"));
            return;
        }

        version = tag;
        lastCheck = QDateTime::currentDateTimeUtc();
        writeState();
        qInfo() << "yt-dlp updated to" << tag;
        finishOk();
    });
}

void ToolManager::finishOk()
{
    busy = false;
    ytDlp = localExe();
    emit summaryChanged();
    emit ready();
}

void ToolManager::finishFail(const QString& error)
{
    busy = false;
    emit summaryChanged();
    emit failed(error);
}

QString ToolManager::ffmpegDir() const
{
    // Own copy next to the app wins, then PATH
    if (QFileInfo::exists(toolsDir + QStringLiteral("/ffmpeg.exe")))
        return toolsDir;
    const QString onPath = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
    return onPath.isEmpty() ? QString() : QFileInfo(onPath).absolutePath();
}

bool ToolManager::hasFfmpeg() const
{
    return !ffmpegDir().isEmpty();
}

QString ToolManager::jsRuntimeName() const
{
    // yt-dlp tries deno by default; node and bun have to be named explicitly
    for (const auto* name : { "deno", "node", "bun" }) {
        if (QFileInfo::exists(toolsDir + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".exe")))
            return QLatin1String(name);
        if (!QStandardPaths::findExecutable(QLatin1String(name)).isEmpty())
            return QLatin1String(name);
    }
    return {};
}

QStringList ToolManager::toolArgs() const
{
    QStringList args;
    const QString ffmpeg = ffmpegDir();
    if (!ffmpeg.isEmpty())
        args << QStringLiteral("--ffmpeg-location") << QDir::toNativeSeparators(ffmpeg);

    const QString js = jsRuntimeName();
    if (!js.isEmpty()) {
        QString exe = toolsDir + QLatin1Char('/') + js + QStringLiteral(".exe");
        if (!QFileInfo::exists(exe))
            exe = QStandardPaths::findExecutable(js);
        args << QStringLiteral("--js-runtimes") << js + QLatin1Char(':') + QDir::toNativeSeparators(exe);
    }
    return args;
}

QString ToolManager::summary() const
{
    QString text = ytDlp.isEmpty() ? tr("yt-dlp: нет")
                                   : QStringLiteral("yt-dlp %1%2").arg(version.isEmpty() ? QStringLiteral("?") : version,
                                                                       fromPath ? tr(" (PATH)") : QString());
    text += hasFfmpeg() ? QStringLiteral(" · ffmpeg ✓") : tr(" · ffmpeg ✗");
    const QString js = jsRuntimeName();
    text += js.isEmpty() ? tr(" · JS ✗") : QStringLiteral(" · %1 ✓").arg(js);
    return text;
}
