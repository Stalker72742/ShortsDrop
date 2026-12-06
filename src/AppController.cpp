#include "AppController.h"

#include "HotkeyHook.h"
#include "Telegram.h"
#include "ToolManager.h"
#include "VideoPool.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDebug>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QNetworkAccessManager>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSettings>
#include <QUrl>

#include <algorithm>

namespace
{
    AppController* s_instance = nullptr;

    QString formatBytes(double bytes)
    {
        if (bytes < 1024 * 1024)
            return QStringLiteral("%1 КБ").arg(bytes / 1024.0, 0, 'f', 0);
        return QStringLiteral("%1 МБ").arg(bytes / (1024.0 * 1024.0), 0, 'f', 1);
    }

    // yt-dlp prints "NA" for missing fields
    double numberOrZero(const QString& text)
    {
        bool ok = false;
        const double value = text.toDouble(&ok);
        return ok ? value : 0.0;
    }

    const QStringList DefaultDownloadHotkey = { "Ctrl", "Alt", "Y" };
    const QStringList DefaultOverlayHotkey = { "Ctrl", "Alt", "U" };
}

AppController::AppController(QObject* parent)
    : QObject(parent)
{
    s_instance = this;

    const QString appDir = QCoreApplication::applicationDirPath();
    settings = new QSettings(appDir + QStringLiteral("/ShortsDrop.ini"), QSettings::IniFormat, this);
    network = new QNetworkAccessManager(this);
    tools = new ToolManager(appDir + QStringLiteral("/tools"), network, this);
    hotkeys = new HotkeyHook(this);
    QDir().mkpath(videosDir());

    loadSettings();

    connect(hotkeys, &HotkeyHook::pressed, this, [this](int id) {
        if (id == DownloadHotkey)
            downloadFromClipboard();
        else if (id == OverlayHotkey)
            m_holdMode ? emit overlayShowRequested(false) : emit overlayToggleRequested();
    });
    connect(hotkeys, &HotkeyHook::released, this, [this](int id) {
        if (id == OverlayHotkey && m_holdMode)
            emit overlayHideRequested();
    });

    connect(tools, &ToolManager::summaryChanged, this, &AppController::toolsSummaryChanged);
    connect(tools, &ToolManager::progress, this, [this](const QString& text, double fraction) {
        setStatus(QStringLiteral("busy"), text, {}, fraction);
    });
    connect(tools, &ToolManager::ready, this, [this]() {
        emit toolsSummaryChanged();
        if (stage == Stage::Tools)
            runYtDlp();
        else if (stage == Stage::Idle && m_phase == QLatin1String("busy"))
            setStatus(QStringLiteral("idle"), tr("Готов. Скопируй ссылку на Shorts и жми хоткей"));
    });
    connect(tools, &ToolManager::failed, this, [this](const QString& error) {
        if (stage == Stage::Tools)
            fail(error);
        else
            setStatus(QStringLiteral("error"), error);
    });
}

AppController::~AppController()
{
    if (process && process->state() != QProcess::NotRunning) {
        process->kill();
        process->waitForFinished(2000);
    }
    if (s_instance == this)
        s_instance = nullptr;
}

AppController* AppController::create(QQmlEngine*, QJSEngine*)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

void AppController::start()
{
    if (!hotkeys->install())
        setStatus(QStringLiteral("error"), tr("Не удалось поставить перехват клавиатуры"));
    else
        setStatus(QStringLiteral("idle"), tr("Готов. Скопируй ссылку на Shorts и жми хоткей"));
    applyHotkeys();
    tools->ensureYtDlp(); // fetch/update in the background right away
}

QString AppController::videosDir() const
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/videos");
}

QString AppController::toolsSummary() const
{
    return tools->summary();
}

int AppController::videoCount() const
{
    return int(VideoPool::entries(videosDir()).size());
}

// ---- Settings --------------------------------------------------------------

void AppController::loadSettings()
{
    m_downloadHotkey = settings->value(QStringLiteral("hotkeys/download"), DefaultDownloadHotkey).toStringList();
    m_overlayHotkey = settings->value(QStringLiteral("hotkeys/overlay"), DefaultOverlayHotkey).toStringList();
    m_holdMode = settings->value(QStringLiteral("overlay/holdMode"), false).toBool();
    m_autoHide = settings->value(QStringLiteral("overlay/autoHide"), true).toBool();
    m_opacity = std::clamp(settings->value(QStringLiteral("overlay/opacity"), 0.92).toDouble(), 0.3, 1.0);
    m_poolSize = std::clamp(settings->value(QStringLiteral("pool/size"), 20).toInt(), 1, 9999);
    m_sendToTelegram = settings->value(QStringLiteral("telegram/send"), true).toBool();
    m_telegramPath = settings->value(QStringLiteral("telegram/path")).toString();
    if (m_telegramPath.isEmpty() || !QFileInfo::exists(m_telegramPath))
        m_telegramPath = Telegram::detectPath();

    const auto pool = VideoPool::entries(videosDir());
    if (!pool.isEmpty())
        m_lastFile = pool.last().path;
}

void AppController::applyHotkeys()
{
    m_downloadHotkeyError = hotkeys->setBinding(DownloadHotkey, m_downloadHotkey) ? QString() : tr("Нужна обычная клавиша");
    m_overlayHotkeyError = hotkeys->setBinding(OverlayHotkey, m_overlayHotkey) ? QString() : tr("Нужна обычная клавиша");
    if (!m_downloadHotkey.isEmpty() && m_downloadHotkey == m_overlayHotkey)
        m_overlayHotkeyError = tr("Совпадает с хоткеем скачивания");
    emit settingsChanged();
}

void AppController::setDownloadHotkey(const QStringList& combo)
{
    m_downloadHotkey = combo;
    settings->setValue(QStringLiteral("hotkeys/download"), combo);
    applyHotkeys();
}

void AppController::setOverlayHotkey(const QStringList& combo)
{
    m_overlayHotkey = combo;
    settings->setValue(QStringLiteral("hotkeys/overlay"), combo);
    applyHotkeys();
}

void AppController::setOverlayHoldMode(bool value)
{
    if (m_holdMode == value)
        return;
    m_holdMode = value;
    settings->setValue(QStringLiteral("overlay/holdMode"), value);
    emit settingsChanged();
}

void AppController::setPoolSize(int value)
{
    value = std::clamp(value, 1, 9999);
    if (m_poolSize == value)
        return;
    m_poolSize = value;
    settings->setValue(QStringLiteral("pool/size"), value);
    emit settingsChanged();
}

void AppController::setTelegramPath(const QString& value)
{
    const QString path = QDir::fromNativeSeparators(value.trimmed());
    if (m_telegramPath == path)
        return;
    m_telegramPath = path;
    settings->setValue(QStringLiteral("telegram/path"), path);
    emit settingsChanged();
}

void AppController::setSendToTelegram(bool value)
{
    if (m_sendToTelegram == value)
        return;
    m_sendToTelegram = value;
    settings->setValue(QStringLiteral("telegram/send"), value);
    emit settingsChanged();
}

void AppController::setAutoHide(bool value)
{
    if (m_autoHide == value)
        return;
    m_autoHide = value;
    settings->setValue(QStringLiteral("overlay/autoHide"), value);
    emit settingsChanged();
}

void AppController::setOverlayOpacity(double value)
{
    value = std::clamp(value, 0.3, 1.0);
    if (qFuzzyCompare(m_opacity, value))
        return;
    m_opacity = value;
    settings->setValue(QStringLiteral("overlay/opacity"), value);
    emit settingsChanged();
}

void AppController::setHotkeysPaused(bool value)
{
    if (m_hotkeysPaused == value)
        return;
    m_hotkeysPaused = value;
    hotkeys->setPaused(value);
    emit hotkeysPausedChanged();
}

QString AppController::keyName(int scanCode) const
{
    return HotkeyHook::keyNameFromScanCode(quint32(scanCode));
}

QPoint AppController::savedOverlayPos() const
{
    return settings->value(QStringLiteral("overlay/pos"), QPoint(-1, -1)).toPoint();
}

void AppController::saveOverlayPos(int x, int y)
{
    settings->setValue(QStringLiteral("overlay/pos"), QPoint(x, y));
}

void AppController::browseTelegram()
{
    const QString path = QFileDialog::getOpenFileName(nullptr, tr("Где Telegram.exe?"),
                                                      QFileInfo(m_telegramPath).absolutePath(),
                                                      QStringLiteral("Telegram.exe (Telegram.exe);;*.exe (*.exe)"));
    if (!path.isEmpty())
        setTelegramPath(path);
}

void AppController::detectTelegram()
{
    const QString path = Telegram::detectPath();
    if (path.isEmpty())
        setStatus(QStringLiteral("error"), tr("Telegram не найден. Запусти его или укажи путь вручную"));
    else
        setTelegramPath(path);
}

void AppController::checkYtDlpUpdate()
{
    if (stage == Stage::Idle)
        tools->ensureYtDlp(true);
}

// ---- Overlay / misc ------------------------------------------------------------

void AppController::toggleOverlay()
{
    emit overlayToggleRequested();
}

void AppController::openVideosFolder()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(videosDir()));
}

void AppController::resendLast()
{
    if (m_lastFile.isEmpty() || !QFileInfo::exists(m_lastFile)) {
        setStatus(QStringLiteral("error"), tr("Нечего отправлять"));
        return;
    }
    sendToTelegramNow(m_lastFile);
}

void AppController::setStatus(const QString& phase, const QString& text, const QString& detail, double progress)
{
    m_phase = phase;
    m_status = text;
    m_detail = detail;
    m_progress = progress;
    emit statusChanged();
}

// ---- Download --------------------------------------------------------------------

QString AppController::normalizeShortsUrl(const QString& text)
{
    static const QRegularExpression re(
        QStringLiteral(R"(^(?:https?://)?(?:www\.|m\.)?youtube\.com/shorts/([A-Za-z0-9_-]{11})(?:[/?#&].*)?$)"),
        QRegularExpression::CaseInsensitiveOption);
    const auto match = re.match(text.trimmed());
    if (!match.hasMatch())
        return {};
    return QStringLiteral("https://www.youtube.com/shorts/") + match.captured(1);
}

void AppController::downloadFromClipboard()
{
    const QString text = QGuiApplication::clipboard()->text();
    const QString url = normalizeShortsUrl(text);
    if (url.isEmpty()) {
        qInfo() << "Clipboard is not a Shorts link:" << text.left(200);
        if (stage == Stage::Idle)
            setStatus(QStringLiteral("error"), tr("В буфере не ссылка на YouTube Shorts"));
        emit overlayShowRequested(true);
        return;
    }

    if (url == currentUrl || queue.contains(url)) {
        emit overlayShowRequested(true);
        return; // already on it
    }
    queue.append(url);
    qInfo() << "Queued" << url;
    emit overlayShowRequested(true);
    if (stage == Stage::Idle)
        beginNext();
    else
        emit statusChanged(); // queue length
}

void AppController::beginNext()
{
    if (queue.isEmpty()) {
        stage = Stage::Idle;
        currentUrl.clear();
        return;
    }
    currentUrl = queue.takeFirst();
    stage = Stage::Tools;
    setStatus(QStringLiteral("busy"), tr("Готовлюсь…"));
    tools->ensureYtDlp();
}

void AppController::runYtDlp()
{
    stage = Stage::Video;
    currentIndex = VideoPool::nextIndex(videosDir());
    finalPath.clear();
    lastError.clear();
    lastDownloaded = 0;
    part = 1;
    lineBuffer.clear();

    const bool ffmpeg = tools->hasFfmpeg();
    // H.264 + AAC first: Telegram plays it inline everywhere. Without ffmpeg
    // only single-file formats work (video and audio already together).
    const QString format = ffmpeg
        ? QStringLiteral("bv*[vcodec^=avc1]+ba[acodec^=mp4a]/bv*[ext=mp4]+ba[ext=m4a]/b[ext=mp4]/bv*+ba/b")
        : QStringLiteral("b[ext=mp4]/b");

    QStringList args = tools->toolArgs();
    args << QStringLiteral("--no-playlist")
         << QStringLiteral("--newline")
         << QStringLiteral("--no-colors")
         << QStringLiteral("--progress")
         << QStringLiteral("--no-mtime")
         << QStringLiteral("-f") << format;
    if (ffmpeg)
        args << QStringLiteral("--merge-output-format") << QStringLiteral("mp4");
    args << QStringLiteral("-o") << QDir::toNativeSeparators(videosDir() + QStringLiteral("/%1.%(ext)s").arg(currentIndex))
         << QStringLiteral("--progress-template")
         << QStringLiteral("download:SDPROG %(progress.downloaded_bytes)s %(progress.total_bytes)s %(progress.total_bytes_estimate)s %(progress.speed)s")
         << QStringLiteral("--print") << QStringLiteral("after_move:SDFILE %(filepath)s")
         << currentUrl;

    if (!process) {
        process = new QProcess(this);
        process->setProcessChannelMode(QProcess::MergedChannels);
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("PYTHONUTF8"), QStringLiteral("1"));
        env.insert(QStringLiteral("PYTHONIOENCODING"), QStringLiteral("utf-8"));
        process->setProcessEnvironment(env);
        connect(process, &QProcess::readyRead, this, [this]() {
            lineBuffer += QString::fromUtf8(process->readAll());
            qsizetype pos;
            while ((pos = lineBuffer.indexOf(QLatin1Char('\n'))) >= 0) {
                const QString line = lineBuffer.left(pos).trimmed();
                lineBuffer.remove(0, pos + 1);
                if (!line.isEmpty())
                    handleYtDlpLine(line);
            }
        });
        connect(process, &QProcess::finished, this, &AppController::ytDlpFinished);
        connect(process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart)
                fail(tr("Не удалось запустить yt-dlp: %1").arg(process->errorString()));
        });
    }

    qInfo() << "yt-dlp" << tools->ytDlpPath() << args;
    setStatus(QStringLiteral("busy"), tr("Получаю информацию о видео…"));
    process->start(tools->ytDlpPath(), args);
}

void AppController::handleYtDlpLine(const QString& line)
{
    if (line.startsWith(QLatin1String("SDPROG "))) {
        const auto parts = line.split(QLatin1Char(' '));
        if (parts.size() < 5)
            return;
        const double done = numberOrZero(parts[1]);
        double total = numberOrZero(parts[2]);
        if (total <= 0)
            total = numberOrZero(parts[3]);
        const double speed = numberOrZero(parts[4]);

        // A new stream (audio after video) starts over from zero
        if (done + 1 < lastDownloaded)
            ++part;
        lastDownloaded = qint64(done);

        QString detail = total > 0 ? QStringLiteral("%1 / %2").arg(formatBytes(done), formatBytes(total)) : formatBytes(done);
        if (speed > 0)
            detail += QStringLiteral(" · %1/с").arg(formatBytes(speed));
        const QString text = part > 1 ? tr("Качаю… (часть %1)").arg(part) : tr("Качаю…");
        setStatus(QStringLiteral("busy"), text, detail, total > 0 ? std::clamp(done / total, 0.0, 1.0) : -1);
        return;
    }

    qInfo().noquote() << "yt-dlp:" << line;

    if (line.startsWith(QLatin1String("SDFILE "))) {
        finalPath = line.mid(7).trimmed();
    } else if (line.startsWith(QLatin1String("ERROR:"))) {
        lastError = line.mid(6).trimmed();
    } else if (line.startsWith(QLatin1String("[Merger]"))) {
        setStatus(QStringLiteral("busy"), tr("Склеиваю видео и звук…"));
    }
}

void AppController::ytDlpFinished(int exitCode, QProcess::ExitStatus status)
{
    if (stage != Stage::Video)
        return;

    // Leftover output without a trailing newline
    if (!lineBuffer.trimmed().isEmpty())
        handleYtDlpLine(lineBuffer.trimmed());
    lineBuffer.clear();

    if (status != QProcess::NormalExit || exitCode != 0 || finalPath.isEmpty() || !QFileInfo::exists(finalPath)) {
        qWarning() << "yt-dlp failed, exit" << exitCode << "path" << finalPath;
        VideoPool::removeIndex(videosDir(), currentIndex);
        fail(lastError.isEmpty() ? tr("yt-dlp завершился с ошибкой (код %1)").arg(exitCode)
                                 : tr("yt-dlp: %1").arg(lastError));
        return;
    }

    VideoPool::prune(videosDir(), m_poolSize);
    m_lastFile = QDir::fromNativeSeparators(finalPath);
    emit poolChanged();
    qInfo() << "Downloaded" << m_lastFile;

    const QString name = QFileInfo(m_lastFile).fileName();
    if (m_sendToTelegram) {
        QString error;
        if (Telegram::sendFile(m_telegramPath, m_lastFile, &error))
            setStatus(QStringLiteral("done"), tr("Готово: %1 → выбери чат в Telegram").arg(name), {}, 1);
        else
            setStatus(QStringLiteral("error"), tr("Скачано %1, но: %2").arg(name, error), {}, 1);
    } else {
        setStatus(QStringLiteral("done"), tr("Готово: %1").arg(name), {}, 1);
    }

    stage = Stage::Idle;
    currentUrl.clear();
    beginNext();
}

void AppController::fail(const QString& message)
{
    qWarning().noquote() << "Download failed:" << message;
    setStatus(QStringLiteral("error"), message);
    stage = Stage::Idle;
    currentUrl.clear();
    beginNext();
}

void AppController::sendToTelegramNow(const QString& file)
{
    QString error;
    const QString name = QFileInfo(file).fileName();
    if (Telegram::sendFile(m_telegramPath, file, &error))
        setStatus(QStringLiteral("done"), tr("%1 → выбери чат в Telegram").arg(name), {}, 1);
    else
        setStatus(QStringLiteral("error"), error);
}
