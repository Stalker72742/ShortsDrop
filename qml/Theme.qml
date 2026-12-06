pragma Singleton
import QtQuick

QtObject {
    readonly property color bg: "#1a1b1e"
    readonly property color bgElevated: "#2a2b30"
    readonly property color bgHover: "#323339"
    readonly property color bgPressed: "#3a3b42"
    readonly property color border: "#34353b"

    readonly property color accent: "#5b8def"
    readonly property color danger: "#e5534b"
    readonly property color success: "#4caf7d"

    readonly property color textPrimary: "#e6e6e8"
    readonly property color textSecondary: "#9a9ba3"
    readonly property color textDisabled: "#5c5d64"

    readonly property int radius: 6
    readonly property int radiusLarge: 12
    readonly property int controlHeight: 30
    readonly property int spacing: 8
    readonly property int padding: 14

    readonly property string fontFamily: "Segoe UI"
    readonly property int fontSmall: 11
    readonly property int fontNormal: 12
    readonly property int fontTitle: 13

    // Segoe MDL2 Assets ships with Windows 10/11
    readonly property string iconFont: "Segoe MDL2 Assets"
    readonly property string iconSettings: ""
    readonly property string iconClose: ""
    readonly property string iconFolder: ""
    readonly property string iconSend: ""
    readonly property string iconDownload: ""
    readonly property string iconRefresh: ""
    readonly property string iconSearch: ""
}
