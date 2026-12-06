import QtQuick
import QtQuick.Layouts
import QtQuick.Window

// Small always-on-top translucent panel: download status + settings.
// Dragged by its header, remembers where it was left.
Window {
    id: win

    flags: Qt.Tool | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    color: "transparent"
    width: 360
    height: card.height
    opacity: App.overlayOpacity
    visible: false
    title: "ShortsDrop"

    property bool settingsOpen: false
    // Shown by a download (not by the user): may hide itself when it's over
    property bool autoShown: false
    readonly property int screenMargin: 24
    readonly property int taskbarSpace: 56

    function showOverlay(automatic) {
        if (!visible) {
            autoShown = automatic
            show()
            raise()
        } else if (!automatic) {
            autoShown = false
        }
        hideTimer.stop()
        scheduleAutoHide()
    }

    function scheduleAutoHide() {
        if (visible && autoShown && App.autoHide && App.phase !== "busy")
            hideTimer.restart()
    }

    function screenAt(px, py) {
        const screens = Qt.application.screens
        for (let i = 0; i < screens.length; ++i) {
            const s = screens[i]
            if (px >= s.virtualX && px < s.virtualX + s.width && py >= s.virtualY && py < s.virtualY + s.height)
                return s
        }
        return null
    }

    // Keep the whole panel on the screen it sits on (it grows when settings open)
    function keepOnScreen() {
        const s = screenAt(x + 10, y + 10) || Qt.application.screens[0]
        const bottom = s.virtualY + s.height - taskbarSpace
        if (y + height > bottom)
            y = Math.max(s.virtualY, bottom - height)
        if (x + width > s.virtualX + s.width)
            x = s.virtualX + s.width - width - screenMargin
    }

    Component.onCompleted: {
        const pos = App.savedOverlayPos()
        if (pos.x >= 0 && screenAt(pos.x + 10, pos.y + 10)) {
            x = pos.x
            y = pos.y
        } else {
            // Bottom-right corner of the primary screen
            const s = Qt.application.screens[0]
            x = s.virtualX + s.width - width - screenMargin
            y = s.virtualY + s.height - height - taskbarSpace
        }
    }

    onHeightChanged: if (visible) keepOnScreen()
    onVisibleChanged: if (visible) keepOnScreen()

    Timer {
        id: savePosTimer
        interval: 400
        onTriggered: App.saveOverlayPos(win.x, win.y)
    }
    onXChanged: if (visible) savePosTimer.restart()
    onYChanged: if (visible) savePosTimer.restart()

    Timer {
        id: hideTimer
        interval: 4000
        onTriggered: {
            if (hover.hovered || win.settingsOpen || App.phase === "busy")
                restart()
            else
                win.hide()
        }
    }

    Connections {
        target: App
        function onOverlayShowRequested(automatic) { win.showOverlay(automatic) }
        function onOverlayToggleRequested() {
            if (win.visible) win.hide()
            else win.showOverlay(false)
        }
        function onOverlayHideRequested() {
            // Hold mode released mid-download: let the download finish on screen
            if (App.phase === "busy") {
                win.autoShown = true
            } else {
                win.hide()
            }
        }
        function onStatusChanged() {
            if (App.phase === "busy") hideTimer.stop()
            else win.scheduleAutoHide()
        }
    }

    Rectangle {
        id: card
        width: parent.width
        height: content.implicitHeight + Theme.padding * 2
        radius: Theme.radiusLarge
        color: Theme.bg
        border.color: Theme.border
        border.width: 1

        HoverHandler { id: hover }

        ColumnLayout {
            id: content
            anchors.fill: parent
            anchors.margins: Theme.padding
            spacing: 10

            // ---- Header: drag area + buttons ----
            RowLayout {
                Layout.fillWidth: true
                spacing: 4

                Item {
                    Layout.fillWidth: true
                    implicitHeight: Theme.controlHeight

                    Row {
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 8
                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            width: 8; height: 8; radius: 4
                            color: App.phase === "busy" ? Theme.accent
                                 : App.phase === "error" ? Theme.danger
                                 : App.phase === "done" ? Theme.success
                                 : Theme.textDisabled
                        }
                        Text {
                            text: "ShortsDrop"
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontTitle
                            font.bold: true
                            color: Theme.textPrimary
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: App.downloadHotkey.join("+")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            color: Theme.textDisabled
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.SizeAllCursor
                        onPressed: win.startSystemMove()
                    }
                }

                FlatButton {
                    icon: Theme.iconFolder; flat: true
                    onClicked: App.openVideosFolder()
                }
                FlatButton {
                    icon: Theme.iconSettings; flat: true
                    textColor: win.settingsOpen ? Theme.accent : Theme.textPrimary
                    onClicked: win.settingsOpen = !win.settingsOpen
                }
                FlatButton {
                    icon: Theme.iconClose; flat: true
                    onClicked: win.hide()
                }
            }

            // ---- Status ----
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6

                Text {
                    Layout.fillWidth: true
                    text: App.statusText
                    wrapMode: Text.Wrap
                    maximumLineCount: 4
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontNormal
                    color: App.phase === "error" ? Theme.danger : Theme.textPrimary
                }

                ProgressLine {
                    Layout.fillWidth: true
                    visible: App.phase === "busy" || App.phase === "done"
                    value: App.phase === "done" ? 1 : App.progress
                    barColor: App.phase === "done" ? Theme.success : Theme.accent
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: App.detailText.length > 0 || App.queueLength > 0
                    Text {
                        Layout.fillWidth: true
                        text: App.detailText
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                        color: Theme.textSecondary
                    }
                    Text {
                        visible: App.queueLength > 0
                        text: "в очереди: " + App.queueLength
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                        color: Theme.textSecondary
                    }
                }
            }

            // ---- Actions ----
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spacing

                FlatButton {
                    Layout.fillWidth: true
                    icon: Theme.iconDownload
                    text: "Из буфера"
                    enabled: App.phase !== "busy"
                    onClicked: App.downloadFromClipboard()
                }
                FlatButton {
                    Layout.fillWidth: true
                    icon: Theme.iconSend
                    text: "Ещё раз в TG"
                    enabled: App.lastFile.length > 0
                    onClicked: App.resendLast()
                }
            }

            // ---- Settings ----
            ColumnLayout {
                Layout.fillWidth: true
                visible: win.settingsOpen
                spacing: 8

                Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }

                SettingRow {
                    label: "Хоткей скачивания"
                    HotkeyRecorder {
                        width: 160
                        combo: App.downloadHotkey
                        errorText: App.downloadHotkeyError
                        onComboCommitted: (c) => App.setDownloadHotkey(c)
                    }
                }
                SettingRow {
                    label: "Хоткей окна"
                    HotkeyRecorder {
                        width: 160
                        combo: App.overlayHotkey
                        errorText: App.overlayHotkeyError
                        onComboCommitted: (c) => App.setOverlayHotkey(c)
                    }
                }
                SettingRow {
                    label: "Хоткей окна работает"
                    Segmented {
                        width: 160
                        options: ["Нажатие", "Удержание"]
                        currentIndex: App.overlayHoldMode ? 1 : 0
                        onActivated: (i) => App.overlayHoldMode = (i === 1)
                    }
                }
                SettingRow {
                    label: "Прятать после загрузки"
                    Segmented {
                        width: 160
                        options: ["Да", "Нет"]
                        currentIndex: App.autoHide ? 0 : 1
                        onActivated: (i) => App.autoHide = (i === 0)
                    }
                }
                SettingRow {
                    label: "Непрозрачность"
                    Stepper {
                        width: 160
                        from: 30; to: 100; step: 5; suffix: "%"
                        value: Math.round(App.overlayOpacity * 100)
                        onValueModified: (v) => App.overlayOpacity = v / 100
                    }
                }
                SettingRow {
                    label: "Хранить видео (сейчас " + App.videoCount + ")"
                    Stepper {
                        width: 160
                        from: 1; to: 999
                        value: App.poolSize
                        onValueModified: (v) => App.poolSize = v
                    }
                }
                SettingRow {
                    label: "Открывать Telegram"
                    Segmented {
                        width: 160
                        options: ["Да", "Нет"]
                        currentIndex: App.sendToTelegram ? 0 : 1
                        onActivated: (i) => App.sendToTelegram = (i === 0)
                    }
                }

                Text {
                    text: "Telegram.exe"
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontNormal
                    color: Theme.textSecondary
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: Theme.controlHeight
                        radius: Theme.radius
                        color: Theme.bgElevated
                        border.width: pathInput.activeFocus ? 1 : 0
                        border.color: Theme.accent
                        TextInput {
                            id: pathInput
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            verticalAlignment: TextInput.AlignVCenter
                            clip: true
                            text: App.telegramPath
                            color: Theme.textPrimary
                            selectionColor: Theme.accent
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            selectByMouse: true
                            onEditingFinished: App.telegramPath = text
                        }
                        Text {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            verticalAlignment: Text.AlignVCenter
                            visible: pathInput.text.length === 0
                            text: "не найден"
                            color: Theme.danger
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                        }
                    }
                    FlatButton { icon: Theme.iconSearch; onClicked: App.detectTelegram() }
                    FlatButton { text: "…"; onClicked: App.browseTelegram() }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        Layout.fillWidth: true
                        text: App.toolsSummary
                        elide: Text.ElideRight
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                        color: Theme.textSecondary
                    }
                    FlatButton {
                        icon: Theme.iconRefresh; flat: true
                        enabled: App.phase !== "busy"
                        onClicked: App.checkYtDlpUpdate()
                    }
                }
                Text {
                    text: "v" + App.version + " · выход — через иконку в трее"
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSmall
                    color: Theme.textDisabled
                }
            }
        }
    }
}
