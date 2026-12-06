#pragma once

#include <QObject>
#include <QPoint>
#include <QProcess>
#include <QQmlEngine>
#include <QStringList>

class QNetworkAccessManager;
class QSettings;
class HotkeyHook;
class ToolManager;

// Everything the overlay shows and edits. Exposed to QML as the `App` singleton.
//
// Flow: hotkey -> link from the clipboard -> must be youtube.com/shorts/<id>
// -> make sure yt-dlp is there and current -> yt-dlp into videos/<N>.mp4
// -> prune the pool -> Telegram.exe -sendpath <file>.
class AppController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(App)
    QML_SINGLETON

    // "idle" | "busy" | "done" | "error"
    Q_PROPERTY(QString phase READ phase NOTIFY statusChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)
    Q_PROPERTY(QString detailText READ detailText NOTIFY statusChanged)
    // 0..1, or < 0 while the amount is unknown
    Q_PROPERTY(double progress READ progress NOTIFY statusChanged)
    Q_PROPERTY(int queueLength READ queueLength NOTIFY statusChanged)
    Q_PROPERTY(QString toolsSummary READ toolsSummary NOTIFY toolsSummaryChanged)
    Q_PROPERTY(QString lastFile READ lastFile NOTIFY poolChanged)
    Q_PROPERTY(int videoCount READ videoCount NOTIFY poolChanged)
    Q_PROPERTY(QString version READ version CONSTANT)

    Q_PROPERTY(QStringList downloadHotkey READ downloadHotkey NOTIFY settingsChanged)
    Q_PROPERTY(QStringList overlayHotkey READ overlayHotkey NOTIFY settingsChanged)
    Q_PROPERTY(QString downloadHotkeyError READ downloadHotkeyError NOTIFY settingsChanged)
    Q_PROPERTY(QString overlayHotkeyError READ overlayHotkeyError NOTIFY settingsChanged)
    Q_PROPERTY(bool overlayHoldMode READ overlayHoldMode WRITE setOverlayHoldMode NOTIFY settingsChanged)
    Q_PROPERTY(int poolSize READ poolSize WRITE setPoolSize NOTIFY settingsChanged)
    Q_PROPERTY(QString telegramPath READ telegramPath WRITE setTelegramPath NOTIFY settingsChanged)
    Q_PROPERTY(bool sendToTelegram READ sendToTelegram WRITE setSendToTelegram NOTIFY settingsChanged)
    Q_PROPERTY(bool autoHide READ autoHide WRITE setAutoHide NOTIFY settingsChanged)
    Q_PROPERTY(double overlayOpacity READ overlayOpacity WRITE setOverlayOpacity NOTIFY settingsChanged)
    Q_PROPERTY(bool hotkeysPaused READ hotkeysPaused WRITE setHotkeysPaused NOTIFY hotkeysPausedChanged)

public:
    // Not default-constructible on purpose: QML must take the instance main() made through create()
    explicit AppController(QObject* parent);
    ~AppController() override;

    static AppController* create(QQmlEngine*, QJSEngine*);

    void start();

    [[nodiscard]] QString phase() const { return m_phase; }
    [[nodiscard]] QString statusText() const { return m_status; }
    [[nodiscard]] QString detailText() const { return m_detail; }
    [[nodiscard]] double progress() const { return m_progress; }
    [[nodiscard]] int queueLength() const { return int(queue.size()); }
    [[nodiscard]] QString toolsSummary() const;
    [[nodiscard]] QString lastFile() const { return m_lastFile; }
    [[nodiscard]] int videoCount() const;
    [[nodiscard]] QString version() const { return QStringLiteral(SD_VERSION); }

    [[nodiscard]] QStringList downloadHotkey() const { return m_downloadHotkey; }
    [[nodiscard]] QStringList overlayHotkey() const { return m_overlayHotkey; }
    [[nodiscard]] QString downloadHotkeyError() const { return m_downloadHotkeyError; }
    [[nodiscard]] QString overlayHotkeyError() const { return m_overlayHotkeyError; }
    [[nodiscard]] bool overlayHoldMode() const { return m_holdMode; }
    [[nodiscard]] int poolSize() const { return m_poolSize; }
    [[nodiscard]] QString telegramPath() const { return m_telegramPath; }
    [[nodiscard]] bool sendToTelegram() const { return m_sendToTelegram; }
    [[nodiscard]] bool autoHide() const { return m_autoHide; }
    [[nodiscard]] double overlayOpacity() const { return m_opacity; }
    [[nodiscard]] bool hotkeysPaused() const { return m_hotkeysPaused; }

    void setOverlayHoldMode(bool value);
    void setPoolSize(int value);
    void setTelegramPath(const QString& value);
    void setSendToTelegram(bool value);
    void setAutoHide(bool value);
    void setOverlayOpacity(double value);
    void setHotkeysPaused(bool value);

    Q_INVOKABLE QString keyName(int scanCode) const;
    Q_INVOKABLE void setDownloadHotkey(const QStringList& combo);
    Q_INVOKABLE void setOverlayHotkey(const QStringList& combo);
    Q_INVOKABLE QPoint savedOverlayPos() const;
    Q_INVOKABLE void saveOverlayPos(int x, int y);
    Q_INVOKABLE void browseTelegram();
    Q_INVOKABLE void detectTelegram();
    Q_INVOKABLE void resendLast();
    Q_INVOKABLE void checkYtDlpUpdate();

public slots:
    void downloadFromClipboard();
    void toggleOverlay();
    void openVideosFolder();

signals:
    void statusChanged();
    void toolsSummaryChanged();
    void poolChanged();
    void settingsChanged();
    void hotkeysPausedChanged();

    // Overlay visibility requests; `automatic` = shown by a download, may auto-hide
    void overlayShowRequested(bool automatic);
    void overlayHideRequested();
    void overlayToggleRequested();

private:
    enum HotkeyId { DownloadHotkey = 1, OverlayHotkey = 2 };
    enum class Stage { Idle, Tools, Video };

    void loadSettings();
    void applyHotkeys();
    void setStatus(const QString& phase, const QString& text, const QString& detail = {}, double progress = -1);
    void beginNext();
    void runYtDlp();
    void handleYtDlpLine(const QString& line);
    void ytDlpFinished(int exitCode, QProcess::ExitStatus status);
    void fail(const QString& message);
    void sendToTelegramNow(const QString& file);

    static QString normalizeShortsUrl(const QString& text);
    [[nodiscard]] QString videosDir() const;

    QSettings* settings = nullptr;
    HotkeyHook* hotkeys = nullptr;
    QNetworkAccessManager* network = nullptr;
    ToolManager* tools = nullptr;
    QProcess* process = nullptr;

    Stage stage = Stage::Idle;
    QStringList queue;
    QString currentUrl;
    int currentIndex = 0;
    QString finalPath;
    QString lastError;
    qint64 lastDownloaded = 0;
    int part = 1;
    QString lineBuffer;

    QString m_phase = QStringLiteral("idle");
    QString m_status;
    QString m_detail;
    double m_progress = 0;
    QString m_lastFile;

    QStringList m_downloadHotkey;
    QStringList m_overlayHotkey;
    QString m_downloadHotkeyError;
    QString m_overlayHotkeyError;
    bool m_holdMode = false;
    int m_poolSize = 20;
    QString m_telegramPath;
    bool m_sendToTelegram = true;
    bool m_autoHide = true;
    double m_opacity = 0.92;
    bool m_hotkeysPaused = false;
};
