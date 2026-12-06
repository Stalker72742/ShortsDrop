import QtQuick

// Two or more mutually exclusive options in one pill
Rectangle {
    id: root

    property var options: []
    property int currentIndex: 0
    signal activated(int index)

    implicitHeight: Theme.controlHeight
    implicitWidth: 200
    radius: Theme.radius
    color: Theme.bgElevated

    Row {
        anchors.fill: parent
        anchors.margins: 3
        Repeater {
            model: root.options
            Rectangle {
                required property int index
                required property string modelData
                width: (root.width - 6) / root.options.length
                height: parent.height
                radius: Theme.radius - 2
                color: index === root.currentIndex ? Theme.accent : (segMouse.containsMouse ? Theme.bgHover : "transparent")
                Text {
                    anchors.centerIn: parent
                    text: parent.modelData
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontNormal
                    color: parent.index === root.currentIndex ? "white" : Theme.textSecondary
                }
                MouseArea {
                    id: segMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: if (parent.index !== root.currentIndex) root.activated(parent.index)
                }
            }
        }
    }
}
