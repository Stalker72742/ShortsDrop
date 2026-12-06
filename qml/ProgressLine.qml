import QtQuick

// Thin progress bar; value < 0 = indeterminate (a sliding chunk)
Rectangle {
    id: root

    property real value: 0
    property color barColor: Theme.accent
    readonly property bool indeterminate: value < 0

    implicitHeight: 4
    radius: 2
    color: Theme.bgElevated
    clip: true

    Rectangle {
        visible: !root.indeterminate
        height: parent.height
        radius: parent.radius
        width: parent.width * Math.max(0, Math.min(1, root.value))
        color: root.barColor
        Behavior on width { NumberAnimation { duration: 150 } }
    }

    Rectangle {
        id: chunk
        visible: root.indeterminate
        height: parent.height
        radius: parent.radius
        width: parent.width * 0.3
        color: root.barColor
        NumberAnimation on x {
            running: root.indeterminate && root.visible
            loops: Animation.Infinite
            from: -chunk.width
            to: root.width
            duration: 1100
            easing.type: Easing.InOutQuad
        }
    }
}
