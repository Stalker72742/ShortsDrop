#include "HotkeyHook.h"

#include <windows.h>

#include <QDebug>
#include <QMetaObject>

namespace
{
    HotkeyHook* s_instance = nullptr;

    struct KeyInfo
    {
        quint32     scanCode; // set 1, 0x100 = extended (E0 prefix), same as Qt's nativeScanCode
        const char* name;
    };

    constexpr KeyInfo Keys[] = {
        { 0x001, "Esc" },
        { 0x002, "1" }, { 0x003, "2" }, { 0x004, "3" }, { 0x005, "4" }, { 0x006, "5" },
        { 0x007, "6" }, { 0x008, "7" }, { 0x009, "8" }, { 0x00A, "9" }, { 0x00B, "0" },
        { 0x00C, "-" }, { 0x00D, "=" }, { 0x00E, "Backspace" }, { 0x00F, "Tab" },
        { 0x010, "Q" }, { 0x011, "W" }, { 0x012, "E" }, { 0x013, "R" }, { 0x014, "T" },
        { 0x015, "Y" }, { 0x016, "U" }, { 0x017, "I" }, { 0x018, "O" }, { 0x019, "P" },
        { 0x01A, "[" }, { 0x01B, "]" }, { 0x01C, "Enter" }, { 0x01D, "Ctrl" },
        { 0x01E, "A" }, { 0x01F, "S" }, { 0x020, "D" }, { 0x021, "F" }, { 0x022, "G" },
        { 0x023, "H" }, { 0x024, "J" }, { 0x025, "K" }, { 0x026, "L" },
        { 0x027, ";" }, { 0x028, "'" }, { 0x029, "`" }, { 0x02A, "Shift" }, { 0x02B, "\\" },
        { 0x02C, "Z" }, { 0x02D, "X" }, { 0x02E, "C" }, { 0x02F, "V" }, { 0x030, "B" },
        { 0x031, "N" }, { 0x032, "M" },
        { 0x033, "," }, { 0x034, "." }, { 0x035, "/" }, { 0x036, "Shift" },
        { 0x037, "Num*" }, { 0x038, "Alt" }, { 0x039, "Space" }, { 0x03A, "CapsLock" },
        { 0x03B, "F1" }, { 0x03C, "F2" }, { 0x03D, "F3" }, { 0x03E, "F4" }, { 0x03F, "F5" },
        { 0x040, "F6" }, { 0x041, "F7" }, { 0x042, "F8" }, { 0x043, "F9" }, { 0x044, "F10" },
        { 0x046, "ScrollLock" },
        { 0x047, "Num7" }, { 0x048, "Num8" }, { 0x049, "Num9" }, { 0x04A, "Num-" },
        { 0x04B, "Num4" }, { 0x04C, "Num5" }, { 0x04D, "Num6" }, { 0x04E, "Num+" },
        { 0x04F, "Num1" }, { 0x050, "Num2" }, { 0x051, "Num3" }, { 0x052, "Num0" },
        { 0x053, "Num." }, { 0x057, "F11" }, { 0x058, "F12" },
        { 0x064, "F13" }, { 0x065, "F14" }, { 0x066, "F15" }, { 0x067, "F16" },
        { 0x068, "F17" }, { 0x069, "F18" }, { 0x06A, "F19" }, { 0x06B, "F20" },
        { 0x06C, "F21" }, { 0x06D, "F22" }, { 0x06E, "F23" }, { 0x076, "F24" },
        { 0x11C, "NumEnter" }, { 0x11D, "Ctrl" }, { 0x135, "Num/" },
        { 0x137, "PrintScreen" }, { 0x138, "Alt" },
        { 0x147, "Home" }, { 0x148, "Up" }, { 0x149, "PgUp" }, { 0x14B, "Left" },
        { 0x14D, "Right" }, { 0x14F, "End" }, { 0x150, "Down" }, { 0x151, "PgDown" },
        { 0x152, "Ins" }, { 0x153, "Del" },
        { 0x15B, "Win" }, { 0x15C, "Win" }, { 0x15D, "Menu" },
    };

    bool isDown(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

    LRESULT CALLBACK hookProc(int code, WPARAM wParam, LPARAM lParam)
    {
        if (code == HC_ACTION && s_instance) {
            // Injected input is handled too (macro keyboards, AutoHotkey). Our own
            // menu-blocker key has scan code 0 and never matches a binding.
            const auto* info = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lParam);
            const bool down = wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN;
            const quint32 scanCode = (info->scanCode & 0xFF) | ((info->flags & LLKHF_EXTENDED) ? 0x100u : 0u);
            if (s_instance->handleKey(scanCode, down))
                return 1;
        }
        return CallNextHookEx(nullptr, code, wParam, lParam);
    }
}

HotkeyHook::HotkeyHook(QObject* parent)
    : QObject(parent)
{
}

HotkeyHook::~HotkeyHook()
{
    if (hook)
        UnhookWindowsHookEx(static_cast<HHOOK>(hook));
    if (s_instance == this)
        s_instance = nullptr;
}

bool HotkeyHook::install()
{
    if (hook)
        return true;
    s_instance = this;
    hook = SetWindowsHookExW(WH_KEYBOARD_LL, hookProc, GetModuleHandleW(nullptr), 0);
    if (!hook)
        qWarning() << "SetWindowsHookEx failed:" << GetLastError();
    return hook != nullptr;
}

QString HotkeyHook::keyNameFromScanCode(quint32 scanCode)
{
    for (const auto& info : Keys) {
        if (info.scanCode == scanCode)
            return QString::fromLatin1(info.name);
    }
    return {};
}

bool HotkeyHook::isModifier(const QString& name)
{
    return name == QLatin1String("Ctrl") || name == QLatin1String("Alt")
        || name == QLatin1String("Shift") || name == QLatin1String("Win");
}

bool HotkeyHook::setBinding(int id, const QStringList& combo)
{
    Binding b;
    for (const auto& key : combo) {
        if (key == QLatin1String("Ctrl"))       b.ctrl = true;
        else if (key == QLatin1String("Alt"))   b.alt = true;
        else if (key == QLatin1String("Shift")) b.shift = true;
        else if (key == QLatin1String("Win"))   b.win = true;
        else {
            if (!b.key.isEmpty())
                return false;
            b.key = key;
        }
    }

    bool known = false;
    for (const auto& info : Keys)
        known = known || b.key == QLatin1String(info.name);
    if (b.key.isEmpty() || !known) {
        bindings.remove(id);
        return false;
    }
    bindings.insert(id, b);
    return true;
}

void HotkeyHook::setPaused(bool value)
{
    paused = value;
    for (auto& b : bindings)
        b.down = false;
}

bool HotkeyHook::handleKey(quint32 scanCode, bool down)
{
    if (paused)
        return false;
    const QString name = keyNameFromScanCode(scanCode);
    if (name.isEmpty() || isModifier(name))
        return false;

    for (auto it = bindings.begin(); it != bindings.end(); ++it) {
        Binding& b = it.value();
        if (b.key != name)
            continue;

        if (!down) {
            // Paired with a swallowed press; modifiers may already be released
            if (!b.down)
                continue;
            b.down = false;
            queueEmit(it.key(), false);
            return true;
        }

        const bool ctrl = isDown(VK_CONTROL);
        const bool alt = isDown(VK_MENU);
        const bool shift = isDown(VK_SHIFT);
        const bool win = isDown(VK_LWIN) || isDown(VK_RWIN);
        if (ctrl != b.ctrl || alt != b.alt || shift != b.shift || win != b.win)
            continue;

        if (!b.down) {
            b.down = true;
            queueEmit(it.key(), true);
            if (b.alt || b.win)
                queueMenuBlocker();
        }
        return true; // autorepeat is swallowed too
    }
    return false;
}

// The hook must return fast (Windows drops slow hooks), so slots run later
void HotkeyHook::queueEmit(int id, bool down)
{
    QMetaObject::invokeMethod(this, [this, id, down]() {
        if (down)
            emit pressed(id);
        else
            emit released(id);
    }, Qt::QueuedConnection);
}

// Alt or Win pressed and released with nothing in between (the key was
// swallowed) opens the focused app's menu bar / the Start menu. A tap of an
// unassigned virtual key in between prevents that.
void HotkeyHook::queueMenuBlocker()
{
    QMetaObject::invokeMethod(this, []() {
        INPUT inputs[2] = {};
        inputs[0].type = INPUT_KEYBOARD;
        inputs[0].ki.wVk = 0xE8;
        inputs[1] = inputs[0];
        inputs[1].ki.dwFlags = KEYEVENTF_KEYUP;
        SendInput(2, inputs, sizeof(INPUT));
    }, Qt::QueuedConnection);
}
