import QtQuick

// Text and/or MDL2 icon button
Rectangle {
    id: root

    property string text: ""
    property string icon: ""
    property color textColor: Theme.textPrimary
    property bool flat: false
    property string toolTip: ""
    signal clicked()

    implicitHeight: Theme.controlHeight
    implicitWidth: text.length > 0 ? row.implicitWidth + 20 : implicitHeight
    radius: Theme.radius
    color: mouse.pressed ? Theme.bgPressed : mouse.containsMouse ? Theme.bgHover : (flat ? "transparent" : Theme.bgElevated)
    opacity: enabled ? 1 : 0.45

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 6
        Text {
            visible: root.icon.length > 0
            anchors.verticalCenter: parent.verticalCenter
            text: root.icon
            font.family: Theme.iconFont
            font.pixelSize: 12
            color: root.textColor
        }
        Text {
            visible: root.text.length > 0
            anchors.verticalCenter: parent.verticalCenter
            text: root.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontNormal
            color: root.textColor
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
