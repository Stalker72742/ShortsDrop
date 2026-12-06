import QtQuick

// Hotkey capture field (same logic as AdvancedVolumeMixer's recorder).
//   - click to start listening; global hotkeys are paused meanwhile
//   - modifiers are collected, a regular key commits "modifiers + key"
//   - Esc or losing focus cancels
// Keys are named by scan code (US layout), so the layout doesn't matter.
Rectangle {
    id: root

    property var combo: []
    property bool listening: false
    property string errorText: ""
    signal comboCommitted(var combo)

    implicitHeight: Theme.controlHeight
    implicitWidth: 150
    radius: Theme.radius
    color: listening ? Theme.bgPressed : (mouseArea.containsMouse ? Theme.bgHover : Theme.bgElevated)
    border.width: listening || errorText.length > 0 ? 1 : 0
    border.color: listening ? Theme.accent : Theme.danger

    readonly property var modifierOrder: ["Ctrl", "Alt", "Shift", "Win"]

    QtObject {
        id: capture
        property var held: []
        property var lastNonEmpty: []
    }

    Timer {
        id: commitTimer
        interval: 100
        onTriggered: root.commit()
    }

    onListeningChanged: App.hotkeysPaused = listening

    function isModifier(name) { return modifierOrder.indexOf(name) !== -1 }
    function hasMainKey(keys) { return keys.some(k => !isModifier(k)) }
    function normalized(keys) {
        const mods = modifierOrder.filter(m => keys.indexOf(m) !== -1)
        return mods.concat(keys.filter(k => !isModifier(k)))
    }

    function commit() {
        if (hasMainKey(capture.lastNonEmpty))
            root.comboCommitted(capture.lastNonEmpty)
        stopListening()
    }

    function stopListening() {
        commitTimer.stop()
        listening = false
        capture.held = []
        capture.lastNonEmpty = []
    }

    function keyName(event) {
        const byScanCode = App.keyName(event.nativeScanCode)
        if (byScanCode.length > 0)
            return byScanCode
        switch (event.key) {
            case Qt.Key_Control: return "Ctrl"
            case Qt.Key_Shift: return "Shift"
            case Qt.Key_Alt: return "Alt"
            case Qt.Key_Meta: return "Win"
        }
        return ""
    }

    function addHeld(name) {
        if (name.length === 0) return
        let held = capture.held
        if (!isModifier(name))
            held = held.filter(k => isModifier(k))
        if (held.indexOf(name) === -1)
            held = held.concat([name])
        capture.held = normalized(held)
        capture.lastNonEmpty = capture.held
        if (!isModifier(name))
            commitTimer.restart()
    }

    function removeHeld(name) {
        capture.held = capture.held.filter(k => k !== name)
        if (capture.held.length === 0 && commitTimer.running)
            commit()
    }

    Keys.onPressed: (event) => {
        if (!root.listening) return
        event.accepted = true
        if (event.key === Qt.Key_Escape && capture.held.length === 0) {
            root.stopListening()
            return
        }
        if (!event.isAutoRepeat)
            addHeld(keyName(event))
    }

    Keys.onReleased: (event) => {
        if (!root.listening || event.isAutoRepeat) return
        event.accepted = true
        removeHeld(keyName(event))
    }

    onActiveFocusChanged: if (!activeFocus && listening) stopListening()

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: {
            if (root.listening) return
            capture.held = []
            capture.lastNonEmpty = []
            root.listening = true
            root.forceActiveFocus()
        }
    }

    Text {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        text: root.listening ? (capture.held.length > 0 ? capture.held.join(" + ") : "Жми клавиши…")
                             : (root.combo.length > 0 ? root.combo.join(" + ") : "Не задан")
        color: root.listening ? Theme.accent
                              : root.errorText.length > 0 ? Theme.danger
                              : (root.combo.length > 0 ? Theme.textPrimary : Theme.textSecondary)
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontNormal
    }

    // Plain tooltip without Controls
    Rectangle {
        visible: root.errorText.length > 0 && mouseArea.containsMouse && !root.listening
        anchors.bottom: parent.top
        anchors.bottomMargin: 4
        anchors.horizontalCenter: parent.horizontalCenter
        width: tip.implicitWidth + 12
        height: tip.implicitHeight + 8
        radius: 4
        color: Theme.bgPressed
        z: 10
        Text {
            id: tip
            anchors.centerIn: parent
            text: root.errorText
            color: Theme.danger
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
        }
    }
}
