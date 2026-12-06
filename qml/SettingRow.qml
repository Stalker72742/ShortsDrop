import QtQuick
import QtQuick.Layouts

// "Label ............ [control]"
RowLayout {
    id: root

    property string label: ""
    default property alias content: holder.data

    spacing: Theme.spacing
    Layout.fillWidth: true

    Text {
        Layout.fillWidth: true
        text: root.label
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontNormal
        color: Theme.textSecondary
        elide: Text.ElideRight
    }
    Item {
        id: holder
        implicitWidth: childrenRect.width
        implicitHeight: Theme.controlHeight
    }
}
