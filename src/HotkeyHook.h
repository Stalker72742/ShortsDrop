#pragma once

#include <QHash>
#include <QObject>
#include <QStringList>

// System-wide hotkeys through a low-level keyboard hook (WH_KEYBOARD_LL).
// RegisterHotKey only reports presses; the overlay's "hold" mode needs the
// release too, so the hook watches both and swallows the matched key.
//
// Keys are matched by scan code (US-layout names, "Y", "F13", "Num5"...), so
// a hotkey recorded on the Russian layout fires on the English one as well.
// A combo is a list like {"Ctrl", "Alt", "Y"}: modifiers + exactly one key.
class HotkeyHook : public QObject
{
    Q_OBJECT
public:
    explicit HotkeyHook(QObject* parent = nullptr);
    ~HotkeyHook() override;

    bool install();

    // Returns false when the combo is not usable (no main key, unknown key)
    bool setBinding(int id, const QStringList& combo);

    // While a hotkey is being recorded in the UI, nothing must be swallowed
    void setPaused(bool paused);

    [[nodiscard]] static QString keyNameFromScanCode(quint32 scanCode);
    [[nodiscard]] static bool isModifier(const QString& name);

    // Called from the hook procedure; true = swallow the event
    bool handleKey(quint32 scanCode, bool down);

signals:
    void pressed(int id);
    void released(int id);

private:
    struct Binding
    {
        QString key;
        bool ctrl = false;
        bool alt = false;
        bool shift = false;
        bool win = false;
        bool down = false; // main key currently held (filters autorepeat, pairs the release)
    };

    void queueEmit(int id, bool down);
    void queueMenuBlocker();

    QHash<int, Binding> bindings;
    bool paused = false;
    void* hook = nullptr;
};
