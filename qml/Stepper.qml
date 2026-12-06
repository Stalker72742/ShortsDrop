import QtQuick

// [-] value [+], wheel works too
Rectangle {
    id: root

    property int value: 0
    property int from: 0
    property int to: 100
    property int step: 1
    property string suffix: ""
    signal valueModified(int value)

    function change(delta) {
        const v = Math.max(from, Math.min(to, value + delta))
        if (v !== value) root.valueModified(v)
    }

    implicitHeight: Theme.controlHeight
    implicitWidth: 120
    radius: Theme.radius
    color: Theme.bgElevated

    FlatButton {
        id: minus
        anchors.left: parent.left
        width: parent.height; height: parent.height
        text: "−"; flat: true
        enabled: root.value > root.from
        onClicked: root.change(-root.step)
    }
    Text {
        anchors.centerIn: parent
        text: root.value + root.suffix
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontNormal
        color: Theme.textPrimary
    }
    FlatButton {
        anchors.right: parent.right
        width: parent.height; height: parent.height
        text: "+"; flat: true
        enabled: root.value < root.to
        onClicked: root.change(root.step)
    }
    WheelHandler {
        onWheel: (event) => root.change(event.angleDelta.y > 0 ? root.step : -root.step)
    }
}
